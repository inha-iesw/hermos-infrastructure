#include "hermos/node/hermos_context.hpp"

#include <dlfcn.h>
#include <gtest/gtest.h>
#include <pthread.h>
#include <rcutils/logging.h>

#include <cerrno>
#include <filesystem>
#include <system_error>
#include <utility>

namespace
{
thread_local bool fail_next_thread = false;
thread_local size_t eventfds_at_failure = 0;

size_t eventfd_count()
{
  size_t count = 0;
  for (const auto & fd : std::filesystem::directory_iterator("/proc/self/fd")) {
    if (std::filesystem::read_symlink(fd) == "anon_inode:[eventfd]") {
      ++count;
    }
  }
  return count;
}
}  // namespace

// Fail the real std::thread constructor once without exhausting process resources.
extern "C" int pthread_create(
  pthread_t * thread, const pthread_attr_t * attr, void * (*start)(void *), void * arg) noexcept
{
  if (std::exchange(fail_next_thread, false)) {
    eventfds_at_failure = eventfd_count();
    return EAGAIN;
  }
  static auto create = reinterpret_cast<decltype(&pthread_create)>(dlsym(RTLD_NEXT, "pthread_create"));
  return create(thread, attr, start, arg);
}

class SignalStartup : public ::testing::TestWithParam<bool>
{
protected:
  void TearDown() override
  {
    fail_next_thread = false;
    hermos::shutdown();
  }
};

TEST_P(SignalStartup, ThreadFailureReleasesContextAndEventfdBeforeRetry)
{
  const auto count = eventfd_count();
  const auto logging = rcutils_logging_get_output_handler();
  hermos::InitOptions options;
  options.configure_logging = GetParam();
  // Keep external loggers from starting their own threads before signal installation.
  const char * argv[] = {"program", "--ros-args", "--disable-external-lib-logs"};
  fail_next_thread = true;
  EXPECT_THROW(hermos::init(3, argv, options), std::system_error);
  EXPECT_EQ(eventfds_at_failure, count + 1);
  EXPECT_FALSE(hermos::ok());
  EXPECT_FALSE(hermos::shutdown_required());
  EXPECT_EQ(hermos::lifetime_id(), 0u);
  EXPECT_EQ(eventfd_count(), count);
  EXPECT_EQ(rcutils_logging_get_output_handler(), logging);

  ASSERT_NO_THROW(hermos::init(3, argv, options));
  EXPECT_TRUE(hermos::ok());
  EXPECT_TRUE(hermos::shutdown_required());
  EXPECT_EQ(eventfd_count(), count + 1);
  hermos::shutdown();
  EXPECT_EQ(eventfd_count(), count);
  EXPECT_FALSE(hermos::shutdown_required());
}

INSTANTIATE_TEST_SUITE_P(OwnsLogging, SignalStartup, ::testing::Bool());
