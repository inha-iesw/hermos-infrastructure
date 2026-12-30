cmake_minimum_required(VERSION 3.14)
project(hermoslib)

# Clang requires explicit C++ standard setting to find standard library headers
if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 17)
endif()

option(COVERAGE "Enable coverage reporting for gcov" OFF)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
  if(COVERAGE)
    add_compile_options(--coverage -g)
    add_link_options(--coverage)
  endif()
endif()

# find dependencies
find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(rclcpp_components REQUIRED)
find_package(rcl_yaml_param_parser REQUIRED)
find_package(rcpputils REQUIRED)
find_package(rmw REQUIRED)
find_package(tracetools REQUIRED)
find_package(LTTngUST REQUIRED)
find_package(hermos_cie_config_msgs REQUIRED)
find_package(hermos_cie_thread_configurator REQUIRED)
find_package(rosgraph_msgs REQUIRED)
find_package(ament_index_cpp REQUIRED)
find_package(message_filters REQUIRED)
find_package(tf2 REQUIRED)
find_package(tf2_ros REQUIRED)
find_package(tf2_msgs REQUIRED)
find_package(geometry_msgs REQUIRED)
find_package(diagnostic_msgs REQUIRED)
find_package(diagnostic_updater REQUIRED)
find_package(glog REQUIRED)
find_package(rosidl_typesupport_introspection_cpp REQUIRED)

add_library(hermos SHARED
  src/hermos.cpp src/hermos_utils.cpp src/hermos_publisher.cpp src/hermos_subscription.cpp
  src/hermos_smart_pointer.cpp src/hermos_callback_info.cpp src/hermos_epoll.cpp src/hermos_epoll_update_dispatcher.cpp src/hermos_timer_info.cpp src/hermos_timer.cpp src/hermos_executor.cpp
  src/hermos_single_threaded_executor.cpp src/hermos_multi_threaded_executor.cpp
  src/hermos_callback_isolated_executor.cpp
  src/hermos_tracepoint_wrapper.c src/hermos_client.cpp src/hermos_service.cpp
  src/node/hermos_node.cpp src/node/hermos_arguments.cpp src/node/hermos_context.cpp src/node/hermos_signal_handler.cpp
  src/node/hermos_only_executor.cpp src/node/hermos_only_single_threaded_executor.cpp src/node/hermos_only_multi_threaded_executor.cpp
  src/node/hermos_only_callback_isolated_executor.cpp src/node/hermos_parameter_service.cpp
  src/cie_client_utils.cpp
  src/internal/type_registry_writer.cpp
  src/node/node_interfaces/node_base.cpp src/node/node_interfaces/node_parameters.cpp src/node/node_interfaces/node_topics.cpp src/node/node_interfaces/node_clock.cpp src/node/node_interfaces/node_time_source.cpp src/node/node_interfaces/node_services.cpp src/node/node_interfaces/node_logging.cpp
  src/bridge/hermos_bridge_utils.cpp src/bridge/hermos_service_bridge.cpp
  src/bridge/performance/hermos_performance_bridge_ipc_event_loop.cpp src/bridge/performance/hermos_performance_bridge_loader.cpp src/bridge/performance/hermos_performance_bridge_manager.cpp
  src/node/tf2/buffer.cpp src/node/tf2/transform_broadcaster.cpp src/node/tf2/transform_listener.cpp src/node/tf2/static_transform_broadcaster.cpp
  src/node/diagnostic_updater/diagnostic_updater.cpp
  src/vendor/rclcpp/generic_service.cpp src/vendor/rclcpp/generic_client.cpp)

ament_target_dependencies(hermos rclcpp rcpputils rmw hermos_cie_thread_configurator rosgraph_msgs hermos_cie_config_msgs ament_index_cpp message_filters tf2 tf2_ros tf2_msgs geometry_msgs diagnostic_msgs diagnostic_updater rosidl_typesupport_introspection_cpp)

target_link_libraries(hermos
  ${rcl_yaml_param_parser_LIBRARIES}
  ${tracetools_LIBRARIES}
  ${LTTNGUST_LIBRARIES}
)

target_include_directories(hermos PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>
  ${rcl_yaml_param_parser_INCLUDE_DIRS}
  ${tracetools_INCLUDE_DIRS}
  ${LTTNGUST_INCLUDE_DIRS}
)

add_executable(hermos_component_container src/hermos_component_container.cpp)

target_link_libraries(hermos_component_container
  hermos
  glog::glog
)

ament_target_dependencies(hermos_component_container rclcpp rclcpp_components)

add_executable(hermos_component_container_mt src/hermos_component_container_mt.cpp)

target_link_libraries(hermos_component_container_mt
  hermos
  glog::glog
)

ament_target_dependencies(hermos_component_container_mt rclcpp rclcpp_components)

add_executable(hermos_component_container_cie src/hermos_component_container_cie.cpp)

target_link_libraries(hermos_component_container_cie
  hermos
  glog::glog
)

ament_target_dependencies(hermos_component_container_cie rclcpp rclcpp_components hermos_cie_thread_configurator)

install(
  TARGETS hermos_component_container hermos_component_container_mt hermos_component_container_cie
  DESTINATION lib/${PROJECT_NAME}
)

install(TARGETS hermos
  EXPORT export_${PROJECT_NAME}
  LIBRARY DESTINATION lib
  ARCHIVE DESTINATION lib
  RUNTIME DESTINATION bin
  INCLUDES DESTINATION include
)

install(
  DIRECTORY include/
  DESTINATION include
)

find_package(Python3 REQUIRED)
include(cmake/heaphook.cmake)

execute_process(
  COMMAND ${Python3_EXECUTABLE} -c "import xml.etree.ElementTree as ET; print(ET.parse('${CMAKE_CURRENT_SOURCE_DIR}/package.xml').getroot().find('version').text)"
  OUTPUT_VARIABLE PACKAGE_VERSION
  OUTPUT_STRIP_TRAILING_WHITESPACE
)

configure_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/include/hermos/hermos_version.hpp.in
  ${CMAKE_CURRENT_BINARY_DIR}/include/hermos/hermos_version.hpp
)

include_directories(${CMAKE_CURRENT_BINARY_DIR}/include)

if(BUILD_TESTING)
  find_package(ament_cmake_gmock REQUIRED)
  find_package(std_msgs REQUIRED)
  find_package(std_srvs REQUIRED)

  add_test(NAME test_install_source_identity
    COMMAND "${Python3_EXECUTABLE}" -m pytest -q
      "${CMAKE_CURRENT_SOURCE_DIR}/test/installation/test_source_identity.py"
      "--junitxml=${CMAKE_CURRENT_BINARY_DIR}/test_results/${PROJECT_NAME}/test_source_identity.xunit.xml")
  set_tests_properties(test_install_source_identity PROPERTIES
    TIMEOUT 30 ENVIRONMENT "PYTHONDONTWRITEBYTECODE=1")
  add_test(NAME test_install_heaphook
    COMMAND "${Python3_EXECUTABLE}" -m pytest -q
      "${CMAKE_CURRENT_SOURCE_DIR}/test/installation/test_heaphook_install.py"
      "--junitxml=${CMAKE_CURRENT_BINARY_DIR}/test_results/${PROJECT_NAME}/test_install_heaphook.xunit.xml")
  set_tests_properties(test_install_heaphook PROPERTIES TIMEOUT 30
    ENVIRONMENT "PYTHONDONTWRITEBYTECODE=1;HERMOS_TEST_PREFIX=${CMAKE_INSTALL_PREFIX}")

  # Unit tests
  add_executable(test_registry_writer_probe test/registry/writer_probe.cpp)
  target_link_libraries(test_registry_writer_probe hermos)
  add_test(NAME test_registry_writer_reader
    COMMAND "${Python3_EXECUTABLE}" -m pytest -q -p no:cacheprovider
      "${CMAKE_CURRENT_SOURCE_DIR}/test/registry/test_writer_reader.py"
      "--junitxml=${CMAKE_CURRENT_BINARY_DIR}/test_results/${PROJECT_NAME}/test_registry_writer_reader.xunit.xml")
  set_tests_properties(test_registry_writer_reader PROPERTIES TIMEOUT 30
    ENVIRONMENT "PYTHONDONTWRITEBYTECODE=1;HERMOS_REGISTRY_WRITER_PROBE=$<TARGET_FILE:test_registry_writer_probe>;PYTHONPATH=${CMAKE_CURRENT_SOURCE_DIR}/../ros2hermos_discovery_agent:$ENV{PYTHONPATH}")

  find_package(rosidl_typesupport_cpp REQUIRED)
  ament_add_gmock(test_unit_${PROJECT_NAME}
    test/unit/test_hermos_utils.cpp
    test/unit/test_hermos_subscription.cpp
    test/unit/test_hermos_signal_handler.cpp
    test/unit/test_hermos_timer.cpp
    test/unit/test_hermos_timer_api.cpp
    test/unit/test_mocked_hermos.cpp
    test/unit/test_publisher_borrow_exception.cpp
    test/unit/test_hermos_executors.cpp
    test/unit/executor/test_executor_ownership.cpp
    test/unit/test_hermos_epoll_event.cpp
    test/unit/test_hermos_epoll_update.cpp
    test/unit/test_hermos_epoll_manager.cpp
    test/unit/test_node_topics.cpp
    test/unit/test_node_base.cpp
    test/unit/test_cie_client_utils.cpp
    test/unit/test_hermos_context.cpp
    test/unit/test_diagnostic_updater.cpp
    test/unit/test_type_registry_writer.cpp
    test/unit/test_hermos_generic_publisher.cpp
    test/unit/test_daemon_bridge_uds.cpp
    test/unit/test_hermos_bridge_uds.cpp
    test/unit/bridge/test_message_validation.cpp
    test/unit/test_discovery_agent_auto_fork.cpp
    test/unit/test_bridge_node_name.cpp)
  target_include_directories(test_unit_${PROJECT_NAME} PRIVATE include src)
  target_link_libraries(test_unit_${PROJECT_NAME} hermos)
  ament_target_dependencies(test_unit_${PROJECT_NAME} std_msgs diagnostic_msgs diagnostic_updater rosidl_typesupport_cpp)
  set_tests_properties(test_unit_${PROJECT_NAME} PROPERTIES
    ENVIRONMENT "GTEST_DEATH_TEST_STYLE=threadsafe"
  )

  # Exercise real same-UID SHM/MQ objects without kernel ioctls or heap preloading.
  ament_add_gtest(test_unit_ipc_access_${PROJECT_NAME}
    test/unit/ipc/test_access.cpp)
  target_include_directories(test_unit_ipc_access_${PROJECT_NAME} PRIVATE include src)
  target_link_libraries(test_unit_ipc_access_${PROJECT_NAME} hermos)
  ament_target_dependencies(test_unit_ipc_access_${PROJECT_NAME} rclcpp)
  set_tests_properties(test_unit_ipc_access_${PROJECT_NAME} PROPERTIES
    ENVIRONMENT "GTEST_DEATH_TEST_STYLE=fast")

  # Subscription teardown must retain endpoint ownership through outstanding messages.
  ament_add_gmock(test_unit_subscription_lifetime_${PROJECT_NAME}
    test/unit/subscription/test_subscription_lifetime.cpp)
  target_include_directories(test_unit_subscription_lifetime_${PROJECT_NAME} PRIVATE include src)
  target_link_libraries(test_unit_subscription_lifetime_${PROJECT_NAME} hermos)
  ament_target_dependencies(test_unit_subscription_lifetime_${PROJECT_NAME} rclcpp std_msgs)
  set_tests_properties(test_unit_subscription_lifetime_${PROJECT_NAME} PROPERTIES
    ENVIRONMENT "GTEST_DEATH_TEST_STYLE=threadsafe")

  # Keep the pthread_create failure injection local to this executable.
  ament_add_gtest(test_unit_signal_startup_${PROJECT_NAME}
    test/unit/node/test_signal_startup.cpp)
  target_link_libraries(test_unit_signal_startup_${PROJECT_NAME} hermos ${CMAKE_DL_LIBS})
  ament_target_dependencies(test_unit_signal_startup_${PROJECT_NAME} rclcpp)
  set_tests_properties(test_unit_signal_startup_${PROJECT_NAME} PROPERTIES TIMEOUT 30)

  ament_add_gmock(test_unit_publisher_borrow_allocation_failure_${PROJECT_NAME}
    test/unit/test_publisher_borrow_allocation_failure.cpp)
  target_include_directories(test_unit_publisher_borrow_allocation_failure_${PROJECT_NAME}
    PRIVATE include src)
  target_link_libraries(test_unit_publisher_borrow_allocation_failure_${PROJECT_NAME} hermos)
  ament_target_dependencies(test_unit_publisher_borrow_allocation_failure_${PROJECT_NAME} rclcpp)

  # tf2 broadcaster unit tests (own kmod / publish_core mocks for TFMessage capture)
  ament_add_gmock(test_unit_tf2_broadcasters_${PROJECT_NAME}
    test/unit/tf2/test_broadcasters.cpp)
  target_include_directories(test_unit_tf2_broadcasters_${PROJECT_NAME} PRIVATE include)
  target_link_libraries(test_unit_tf2_broadcasters_${PROJECT_NAME} hermos)
  ament_target_dependencies(test_unit_tf2_broadcasters_${PROJECT_NAME}
    geometry_msgs tf2 tf2_msgs tf2_ros)
  set_tests_properties(test_unit_tf2_broadcasters_${PROJECT_NAME} PROPERTIES
    ENVIRONMENT "GTEST_DEATH_TEST_STYLE=threadsafe"
  )

  # tf2 buffer unit tests (no kmod / no publish path needed)
  ament_add_gmock(test_unit_tf2_buffer_${PROJECT_NAME}
    test/unit/tf2/test_buffer.cpp)
  target_include_directories(test_unit_tf2_buffer_${PROJECT_NAME} PRIVATE include)
  target_link_libraries(test_unit_tf2_buffer_${PROJECT_NAME} hermos)
  ament_target_dependencies(test_unit_tf2_buffer_${PROJECT_NAME}
    geometry_msgs rclcpp tf2 tf2_ros)
  set_tests_properties(test_unit_tf2_buffer_${PROJECT_NAME} PROPERTIES
    ENVIRONMENT "GTEST_DEATH_TEST_STYLE=threadsafe"
  )

  # tf2 transform listener unit tests (own subscription-side mocks for kmod / mqueue bypass)
  ament_add_gmock(test_unit_tf2_transform_listener_${PROJECT_NAME}
    test/unit/tf2/test_transform_listener.cpp)
  target_include_directories(test_unit_tf2_transform_listener_${PROJECT_NAME} PRIVATE include src)
  target_link_libraries(test_unit_tf2_transform_listener_${PROJECT_NAME} hermos)
  ament_target_dependencies(test_unit_tf2_transform_listener_${PROJECT_NAME}
    geometry_msgs rclcpp tf2 tf2_msgs tf2_ros)
  set_tests_properties(test_unit_tf2_transform_listener_${PROJECT_NAME} PROPERTIES
    ENVIRONMENT "GTEST_DEATH_TEST_STYLE=threadsafe"
  )

  # Message filters unit tests (with ioctl mock)
  ament_add_gmock(test_unit_message_filters_${PROJECT_NAME}
    test/unit/message_filters/test_simple.cpp
    test/unit/message_filters/test_pass_through.cpp
    test/unit/message_filters/test_exact_time.cpp
    test/unit/message_filters/test_approximate_time.cpp
    test/unit/message_filters/test_synchronizer.cpp
    test/unit/message_filters/ioctl_mock_for_mf.cpp)
  target_include_directories(test_unit_message_filters_${PROJECT_NAME} PRIVATE include)
  target_link_libraries(test_unit_message_filters_${PROJECT_NAME} hermos)
  ament_target_dependencies(test_unit_message_filters_${PROJECT_NAME} message_filters)
  set_tests_properties(test_unit_message_filters_${PROJECT_NAME} PROPERTIES
    ENVIRONMENT "GTEST_DEATH_TEST_STYLE=threadsafe"
  )

  # Message filters integration tests (requires kernel module, no mock)
  ament_add_gmock(test_integration_message_filters_${PROJECT_NAME}
    test/integration/message_filters/test_subscriber.cpp
    test/integration/message_filters/test_synchronizer.cpp)
  target_include_directories(test_integration_message_filters_${PROJECT_NAME} PRIVATE include)
  target_link_libraries(test_integration_message_filters_${PROJECT_NAME} hermos)
  ament_target_dependencies(test_integration_message_filters_${PROJECT_NAME} std_msgs message_filters)
  set_tests_properties(test_integration_message_filters_${PROJECT_NAME} PROPERTIES
    ENVIRONMENT "GTEST_DEATH_TEST_STYLE=threadsafe;LD_PRELOAD=${CMAKE_INSTALL_PREFIX}/lib/libhermos_heaphook.so:$ENV{LD_PRELOAD}"
    LABELS "requires_kernel_module;requires_heaphook"
  )

  # Integration tests (with ioctl mock, no kernel module required)
  ament_add_gmock(test_integration_${PROJECT_NAME}
    test/integration/test_hermos_single_threaded_executor.cpp
    test/integration/test_hermos_multi_threaded_executor.cpp
    test/integration/src/ioctl_mock.cpp
    test/integration/src/node_for_executor_test.cpp)
  target_include_directories(test_integration_${PROJECT_NAME} PRIVATE test/integration/include)
  target_link_libraries(test_integration_${PROJECT_NAME} hermos)
  ament_target_dependencies(test_integration_${PROJECT_NAME}
    hermos_cie_config_msgs
    std_msgs)
  set_tests_properties(test_integration_${PROJECT_NAME} PROPERTIES
    ENVIRONMENT "GTEST_DEATH_TEST_STYLE=threadsafe"
    TIMEOUT 300
  )

  # HermosOnly callback isolated executor integration test (requires kernel module, no mock)
  ament_add_gmock(test_integration_hermos_only_callback_isolated_executor_${PROJECT_NAME}
    test/integration/test_hermos_only_callback_isolated_executor.cpp)
  target_link_libraries(test_integration_hermos_only_callback_isolated_executor_${PROJECT_NAME} hermos)
  ament_target_dependencies(test_integration_hermos_only_callback_isolated_executor_${PROJECT_NAME}
    hermos_cie_config_msgs)
  set_tests_properties(test_integration_hermos_only_callback_isolated_executor_${PROJECT_NAME} PROPERTIES
    ENVIRONMENT "GTEST_DEATH_TEST_STYLE=threadsafe;LD_PRELOAD=${CMAKE_INSTALL_PREFIX}/lib/libhermos_heaphook.so:$ENV{LD_PRELOAD}"
    TIMEOUT 120
    LABELS "requires_kernel_module;requires_heaphook"
  )

  # hermos::Node construction integration test (requires kernel module, no mock)
  ament_add_gmock(test_integration_hermos_node_${PROJECT_NAME}
    test/integration/test_hermos_node.cpp)
  target_link_libraries(test_integration_hermos_node_${PROJECT_NAME} hermos)
  set_tests_properties(test_integration_hermos_node_${PROJECT_NAME} PROPERTIES
    ENVIRONMENT "GTEST_DEATH_TEST_STYLE=threadsafe;LD_PRELOAD=${CMAKE_INSTALL_PREFIX}/lib/libhermos_heaphook.so:$ENV{LD_PRELOAD}"
    TIMEOUT 60
    LABELS "requires_kernel_module;requires_heaphook"
  )

  # diagnostic_updater integration test (requires kernel module, no mock).
  # Black-box test of hermos::Updater observed via a real hermos::Subscription
  # on /diagnostics.
  ament_add_gmock(test_integration_diagnostic_updater_${PROJECT_NAME}
    test/integration/test_diagnostic_updater.cpp)
  target_link_libraries(test_integration_diagnostic_updater_${PROJECT_NAME} hermos)
  ament_target_dependencies(test_integration_diagnostic_updater_${PROJECT_NAME}
    diagnostic_msgs diagnostic_updater)
  set_tests_properties(test_integration_diagnostic_updater_${PROJECT_NAME} PROPERTIES
    ENVIRONMENT "GTEST_DEATH_TEST_STYLE=threadsafe;LD_PRELOAD=${CMAKE_INSTALL_PREFIX}/lib/libhermos_heaphook.so:$ENV{LD_PRELOAD}"
    TIMEOUT 60
    LABELS "requires_kernel_module;requires_heaphook"
  )

  # Epoll update integration test (requires kernel module, no mock)
  ament_add_gmock(test_integration_hermos_epoll_update_${PROJECT_NAME}
    test/integration/test_hermos_epoll_update.cpp)
  target_link_libraries(test_integration_hermos_epoll_update_${PROJECT_NAME} hermos)
  ament_target_dependencies(test_integration_hermos_epoll_update_${PROJECT_NAME}
    hermos_cie_config_msgs)
  set_tests_properties(test_integration_hermos_epoll_update_${PROJECT_NAME} PROPERTIES
    ENVIRONMENT "GTEST_DEATH_TEST_STYLE=threadsafe;LD_PRELOAD=${CMAKE_INSTALL_PREFIX}/lib/libhermos_heaphook.so:$ENV{LD_PRELOAD}"
    TIMEOUT 120
    LABELS "requires_kernel_module;requires_heaphook"
  )

  # hermos::init(),ok(),shutdown() integration test (requires kernel module, no mock)
  ament_add_gmock(test_integration_hermos_init_ok_shutdown_${PROJECT_NAME}
    test/integration/test_hermos_init_ok_shutdown.cpp)
  target_link_libraries(test_integration_hermos_init_ok_shutdown_${PROJECT_NAME} hermos)
  ament_target_dependencies(test_integration_hermos_init_ok_shutdown_${PROJECT_NAME}
    hermos_cie_config_msgs)
  set_tests_properties(test_integration_hermos_init_ok_shutdown_${PROJECT_NAME} PROPERTIES
    ENVIRONMENT "GTEST_DEATH_TEST_STYLE=threadsafe;LD_PRELOAD=${CMAKE_INSTALL_PREFIX}/lib/libhermos_heaphook.so:$ENV{LD_PRELOAD}"
    TIMEOUT 120
    LABELS "requires_kernel_module;requires_heaphook"
  )

  # GenericSubscription integration test (requires kernel module, no mock)
  ament_add_gmock(test_integration_generic_subscription_${PROJECT_NAME}
    test/integration/test_hermos_generic_subscription.cpp)
  target_include_directories(test_integration_generic_subscription_${PROJECT_NAME} PRIVATE include)
  target_link_libraries(test_integration_generic_subscription_${PROJECT_NAME} hermos)
  ament_target_dependencies(test_integration_generic_subscription_${PROJECT_NAME}
    std_msgs rosidl_typesupport_cpp)
  set_tests_properties(test_integration_generic_subscription_${PROJECT_NAME} PROPERTIES
    ENVIRONMENT "GTEST_DEATH_TEST_STYLE=threadsafe;LD_PRELOAD=${CMAKE_INSTALL_PREFIX}/lib/libhermos_heaphook.so:$ENV{LD_PRELOAD}"
    TIMEOUT 60
    LABELS "requires_kernel_module;requires_heaphook"
  )

  # GenericPublisher integration test (requires kernel module, no mock)
  ament_add_gmock(test_integration_generic_publisher_${PROJECT_NAME}
    test/integration/test_hermos_generic_publisher.cpp)
  target_include_directories(test_integration_generic_publisher_${PROJECT_NAME} PRIVATE include)
  target_link_libraries(test_integration_generic_publisher_${PROJECT_NAME} hermos)
  ament_target_dependencies(test_integration_generic_publisher_${PROJECT_NAME}
    std_msgs rosidl_typesupport_cpp)
  set_tests_properties(test_integration_generic_publisher_${PROJECT_NAME} PROPERTIES
    ENVIRONMENT "GTEST_DEATH_TEST_STYLE=threadsafe;LD_PRELOAD=${CMAKE_INSTALL_PREFIX}/lib/libhermos_heaphook.so:$ENV{LD_PRELOAD}"
    TIMEOUT 60
    LABELS "requires_kernel_module;requires_heaphook"
  )

  # Client integration test (requires kernel module, no mock)
  ament_add_gmock(test_integration_client_${PROJECT_NAME}
    test/integration/test_hermos_client.cpp)
  target_include_directories(test_integration_client_${PROJECT_NAME} PRIVATE include)
  target_link_libraries(test_integration_client_${PROJECT_NAME} hermos)
  ament_target_dependencies(test_integration_client_${PROJECT_NAME} std_srvs)
  set_tests_properties(test_integration_client_${PROJECT_NAME} PROPERTIES
    ENVIRONMENT "GTEST_DEATH_TEST_STYLE=threadsafe;LD_PRELOAD=${CMAKE_INSTALL_PREFIX}/lib/libhermos_heaphook.so:$ENV{LD_PRELOAD}"
    TIMEOUT 60
    LABELS "requires_kernel_module;requires_heaphook"
  )

  # Integration tests for hermos_heaphook
  add_library(initialize_shutdown_mock SHARED test/integration/src/initialize_shutdown_mock.cpp)
  set_target_properties(initialize_shutdown_mock PROPERTIES
      OUTPUT_NAME "initialize_shutdown_mock"
      LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib
  )
  install(TARGETS initialize_shutdown_mock
      LIBRARY DESTINATION lib
  )

  ament_add_gmock(test_integration_hermos_heaphook
    test/integration/test_hermos_heaphook.cpp)
  target_link_libraries(test_integration_hermos_heaphook hermos)
  set_tests_properties(test_integration_hermos_heaphook PROPERTIES
    ENVIRONMENT "GTEST_DEATH_TEST_STYLE=threadsafe;LD_PRELOAD=${CMAKE_INSTALL_PREFIX}/lib/libinitialize_shutdown_mock.so:${CMAKE_INSTALL_PREFIX}/lib/libhermos_heaphook.so:"
    LABELS "requires_heaphook")
endif()

ament_export_targets(export_${PROJECT_NAME} HAS_LIBRARY_TARGET)
ament_export_include_directories(include)
ament_export_dependencies(hermos_cie_thread_configurator hermos_cie_config_msgs message_filters tf2 tf2_ros tf2_msgs geometry_msgs diagnostic_msgs diagnostic_updater)
ament_package()
