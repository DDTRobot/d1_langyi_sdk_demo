cmake_minimum_required(VERSION 3.16)
project(ros2_cmd_receiver)

if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 17)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(geometry_msgs REQUIRED)
find_package(ddt_msgs REQUIRED)
find_package(d1_bringup REQUIRED)

include_directories(include)

add_executable(${PROJECT_NAME}_node src/ros2_cmd_receiver_node.cpp)
ament_target_dependencies(${PROJECT_NAME}_node
  rclcpp
  geometry_msgs
)

add_library(${PROJECT_NAME}_lib SHARED src/network_cmd_node.cpp)
ament_target_dependencies(${PROJECT_NAME}_lib
  rclcpp
  ddt_msgs
  d1_bringup
)

add_executable(network_cmd_node src/network_cmd_main.cpp)
target_link_libraries(network_cmd_node ${PROJECT_NAME}_lib)
ament_target_dependencies(network_cmd_node
  rclcpp
  ddt_msgs
  d1_bringup
)

install(TARGETS ${PROJECT_NAME}_node network_cmd_node ${PROJECT_NAME}_lib
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION lib/${PROJECT_NAME}
)

install(DIRECTORY include/
  DESTINATION include
)

install(DIRECTORY launch/
  DESTINATION share/${PROJECT_NAME}/launch
)

install(DIRECTORY config/
  DESTINATION share/${PROJECT_NAME}/config
)

ament_export_dependencies(rclcpp geometry_msgs ddt_msgs d1_bringup)
ament_export_include_directories(include)
ament_export_libraries(${PROJECT_NAME}_lib)

ament_package()
