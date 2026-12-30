#pragma once

#include "hermos/hermos_public_api.hpp"
#include "hermos/node/hermos_arguments.hpp"

#include <cstdint>
#include <mutex>
#include <string>

namespace hermos
{

/** @brief Select ownership of process-global services during initialization. */
struct InitOptions
{
  /**
   * @brief Configure rcl logging and finalize it on explicit Hermos shutdown.
   *
   * Set false when an embedding runtime owns logging. That runtime must keep
   * logging available until Hermos shutdown completes.
   */
  bool configure_logging = true;
};

class Context
{
  struct CommandLineParams
  {
    std::string node_name;
  };

public:
  CommandLineParams command_line_params;

  void init(int argc, char const * const * argv);
  /**
   * @brief Initialize context state using the selected logging policy.
   *
   * An initialized context ignores subsequent options. Direct Context users
   * manage logging cleanup themselves; Context::shutdown() only invalidates state.
   * Use hermos::init()/shutdown() to manage the process-global lifetime.
   *
   * @param argc Number of command-line arguments.
   * @param argv Borrowed argument array; may be null when argc is zero.
   * @param options Logging policy for this initialization.
   * @return Nothing.
   * @throws std::runtime_error If ROS arguments cannot be parsed.
   */
  void init(int argc, char const * const * argv, const InitOptions & options);
  void shutdown();
  bool is_initialized() const { return initialized_; }

  const rcl_arguments_t * get_parsed_arguments() const
  {
    return parsed_arguments_.is_valid() ? parsed_arguments_.get() : nullptr;
  }

private:
  bool initialized_ = false;
  ParsedArguments parsed_arguments_;
};

extern Context g_context;
extern std::mutex g_context_mtx;

/**
 * @brief Initialize Hermos with standalone logging ownership.
 *
 * Equivalent to init(argc, argv, InitOptions{}).
 *
 * @param argc Number of command-line arguments.
 * @param argv Borrowed argument array; may be null when argc is zero.
 * @return Nothing.
 */
HERMOS_PUBLIC
void init(int argc, char const * const * argv);

/**
 * @brief Initialize Hermos with explicit process-global logging ownership.
 *
 * Must precede creation of hermos::Node. An already initialized context keeps
 * its original policy. Signal handler installation and chaining are unchanged.
 *
 * @param argc Number of command-line arguments.
 * @param argv Borrowed argument array; may be null when argc is zero.
 * @param options Set configure_logging=false to preserve an embedding runtime's logging.
 * @return Nothing.
 * @pre Serialize init/shutdown calls and explicitly shut down each lifetime before restarting.
 * @throws std::runtime_error If ROS arguments cannot be parsed.
 * @throws std::system_error If the signal thread cannot start. Any lifetime started by this
 *   call is shut down before the exception propagates, so initialization can be retried.
 */
HERMOS_PUBLIC
void init(int argc, char const * const * argv, const InitOptions & options);

/**
 * @brief Stop Hermos and finalize only logging owned by its initialization.
 *
 * Explicit shutdown is required even after a signal invalidates the context.
 * Calls without an owned logging lifetime leave external logging untouched.
 *
 * @return Nothing.
 */
HERMOS_PUBLIC
void shutdown();

/// @brief Check whether Hermos context is valid (initialized and not shutdown).
/// This is the counterpart of rclcpp::ok() for hermos::Node.
HERMOS_PUBLIC
bool ok();

/**
 * @brief Check whether an initialization still awaits its explicit shutdown().
 *
 * Unlike ok(), this stays true after a signal invalidates the context, because the
 * signal handlers and any owned logging remain in place until shutdown() completes.
 *
 * @return True from a successful context initialization until shutdown() has finished.
 */
HERMOS_PUBLIC
bool shutdown_required();

/**
 * @brief Identify the initialization that still awaits its explicit shutdown().
 *
 * Lets a caller that shares the process-global context recognize that someone else has
 * shut it down or replaced it. Values are never reused within a process.
 *
 * @return Nonzero exactly while shutdown_required() is true, otherwise 0.
 */
HERMOS_PUBLIC
uint64_t lifetime_id();

/**
 * @brief Initialize Hermos only if no other initialization is active or awaits its shutdown().
 *
 * Unlike init(), this never joins or replaces a lifetime started by someone else, including one
 * that a signal has stopped. The check and the start are one operation with respect to init(),
 * shutdown() and shutdown_lifetime() on other threads.
 *
 * @param argc Number of command-line arguments.
 * @param argv Borrowed argument array; may be null when argc is zero.
 * @param options Logging policy for this initialization.
 * @return lifetime_id() of the started lifetime. 0 if another one exists, which is left untouched.
 * @throws Any exception described for init(). Nothing stays initialized then.
 */
HERMOS_PUBLIC
uint64_t start_lifetime(int argc, char const * const * argv, const InitOptions & options);

/**
 * @brief Do what shutdown() does, but only to the given lifetime.
 *
 * The check and the shutdown are one operation with respect to init(), start_lifetime() and
 * shutdown() on other threads, so a lifetime that replaced the given one is never affected.
 *
 * @param lifetime Value returned by start_lifetime() or lifetime_id().
 * @return True if this call shut that lifetime down, false if it had already ended.
 */
HERMOS_PUBLIC
bool shutdown_lifetime(uint64_t lifetime);

}  // namespace hermos
