// Copyright 2026
// SPDX-License-Identifier: Apache-2.0

#include "hermos/hermos_utils.hpp"
#include "hermos/internal/type_registry_writer.hpp"

#include <unistd.h>

#include <cstdlib>
#include <iostream>

int main(int argc, char ** argv)
{
  // Simulate heaphook registration before an application changes its environment.
  if (argc == 2) {
    (void)hermos::get_process_domain_id();
    if (setenv("ROS_DOMAIN_ID", argv[1], 1) != 0) return 1;
  }
  auto & writer = hermos::internal::TypeRegistryWriter::instance();
  writer.register_type("/registry_contract", "std_msgs/msg/String", "pub", "/writer");
  writer.register_type("/registry_contract", "std_msgs/msg/String", "sub", "/reader");
  // Keep the real PID/start identity alive until the reader finishes its assertions.
  std::cout << getpid() << std::endl;
  return std::cin.get() == 'q' ? 0 : 1;
}
