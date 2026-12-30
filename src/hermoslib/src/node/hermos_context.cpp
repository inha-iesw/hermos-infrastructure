#include "hermos/node/hermos_context.hpp"

#include "hermos/hermos_tracepoint_wrapper.h"
#include "hermos_signal_handler.hpp"

#include <rcl/arguments.h>
#include <rcl/error_handling.h>
#include <rcl/logging.h>
#include <rcutils/logging.h>
#include <rcutils/logging_macros.h>

namespace hermos
{

Context g_context;
std::mutex g_context_mtx;

namespace
{
// Held for a whole initialization or shutdown, which release g_context_mtx midway. Taken before
// g_context_mtx, and never by the signal thread, which a shutdown joins.
std::mutex g_lifecycle_mtx;
// Protected by g_context_mtx; signal-driven context invalidation does not release logging.
bool g_owns_logging = false;
// Protected by g_context_mtx; set by init() and cleared only when shutdown() has finished.
uint64_t g_lifetime_id = 0;
// Protected by g_context_mtx.
uint64_t g_last_lifetime_id = 0;

// Both require g_lifecycle_mtx.
uint64_t init_locked(int argc, char const * const * argv, const InitOptions & options);
void shutdown_locked();
}  // namespace

void Context::init(int argc, char const * const * argv)
{
  init(argc, argv, InitOptions{});
}

void Context::init(int argc, char const * const * argv, const InitOptions & options)
{
  if (initialized_) {
    return;
  }

  // Copy argv into a safe container to avoid pointer arithmetic
  std::vector<std::string> args;
  args.reserve(static_cast<size_t>(argc));
  for (int i = 0; i < argc; ++i) {
    args.emplace_back(argv[i]);  // NOLINT(cppcoreguidelines-pro-bounds-pointer-arithmetic)
  }

  parsed_arguments_ = parse_arguments(args);

  // Initialize rcl logging so that RCLCPP_INFO/WARN/etc. are written to
  // ~/.ros/log/ files via rcl_logging_spdlog, matching rclcpp::init() behavior.
  // This also applies --log-level from parsed_arguments_ via
  // rcl_arguments_get_log_levels() internally.
  // rcl_logging_configure_with_output_handler reads --disable-stdout-logs and
  // --disable-external-lib-logs from parsed_arguments_ and registers only the
  // enabled sub-handlers inside rcl_logging_multiple_output_handler, so stdout
  // can be suppressed while file logging via spdlog is preserved.
  if (options.configure_logging) {
    rcl_allocator_t allocator = rcl_get_default_allocator();
    rcl_ret_t ret = rcl_logging_configure_with_output_handler(
      parsed_arguments_.get(), &allocator, rcl_logging_multiple_output_handler);
    if (ret != RCL_RET_OK) {
      RCUTILS_LOG_ERROR_NAMED(
        "hermos", "Failed to configure logging: %s", rcl_get_error_string().str);
      rcl_reset_error();
    }
  }

  initialized_ = true;
  TRACEPOINT(hermos_init, static_cast<const void *>(this));
}

void Context::shutdown()
{
  if (!initialized_) {
    return;
  }
  initialized_ = false;
}

void init(int argc, char const * const * argv)
{
  init(argc, argv, InitOptions{});
}

void init(int argc, char const * const * argv, const InitOptions & options)
{
  std::lock_guard<std::mutex> lifecycle(g_lifecycle_mtx);
  init_locked(argc, argv, options);
}

uint64_t start_lifetime(int argc, char const * const * argv, const InitOptions & options)
{
  std::lock_guard<std::mutex> lifecycle(g_lifecycle_mtx);
  {
    std::lock_guard<std::mutex> lock(g_context_mtx);
    // A lifetime stopped by a signal still owns the signal handlers and maybe the logging.
    if (g_context.is_initialized() || g_lifetime_id != 0) {
      return 0;
    }
  }
  return init_locked(argc, argv, options);
}

void shutdown()
{
  std::lock_guard<std::mutex> lifecycle(g_lifecycle_mtx);
  shutdown_locked();
}

bool shutdown_lifetime(const uint64_t lifetime)
{
  std::lock_guard<std::mutex> lifecycle(g_lifecycle_mtx);
  if (lifetime == 0 || lifetime_id() != lifetime) {
    return false;
  }
  shutdown_locked();
  return true;
}

namespace
{
// Returns the ID of the lifetime it started, or 0 if the context was already initialized.
uint64_t init_locked(int argc, char const * const * argv, const InitOptions & options)
{
  uint64_t started = 0;
  {
    std::lock_guard<std::mutex> lock(g_context_mtx);
    if (!g_context.is_initialized()) {
      g_context.init(argc, argv, options);
      g_owns_logging = g_owns_logging || options.configure_logging;
      started = g_lifetime_id = ++g_last_lifetime_id;
    }
  }
  try {
    SignalHandler::install();
  } catch (...) {
    if (started != 0) {
      shutdown_locked();
    }
    throw;
  }
  return started;
}

void shutdown_locked()
{
  bool finalize_logging;
  {
    std::lock_guard<std::mutex> lock(g_context_mtx);
    g_context.shutdown();
    finalize_logging = g_owns_logging;
    g_owns_logging = false;
  }

  SignalHandler::notify_all_executors();
  SignalHandler::uninstall();

  if (finalize_logging) {
    rcl_ret_t ret = rcl_logging_fini();
    if (ret != RCL_RET_OK) {
      RCUTILS_LOG_ERROR_NAMED(
        "hermos", "Failed to finalize logging: %s", rcl_get_error_string().str);
      rcl_reset_error();
    }
  }

  std::lock_guard<std::mutex> lock(g_context_mtx);
  g_lifetime_id = 0;
}
}  // namespace

bool ok()
{
  std::lock_guard<std::mutex> lock(g_context_mtx);
  return g_context.is_initialized();
}

bool shutdown_required()
{
  return lifetime_id() != 0;
}

uint64_t lifetime_id()
{
  std::lock_guard<std::mutex> lock(g_context_mtx);
  return g_lifetime_id;
}

}  // namespace hermos
