cmake_minimum_required(VERSION 3.8)
project(my_composition)

find_package(rclcpp REQUIRED)
find_package(rclcpp_components REQUIRED)
find_package(composition_interfaces REQUIRED)   # 新增
find_package(std_msgs REQUIRED)
find_package(class_loader REQUIRED)

# Talker 组件
add_library(talker_component SHARED src/talker_component.cpp)
target_link_libraries(talker_component
  PUBLIC
    rclcpp::rclcpp
    rclcpp_components::component
    ${std_msgs_TARGETS}
)
rclcpp_components_register_nodes(talker_component "my_composition::Talker")

# Listener 组件
add_library(listener_component SHARED src/listener_component.cpp)
target_link_libraries(listener_component
  PUBLIC
    rclcpp::rclcpp
    rclcpp_components::component
    ${std_msgs_TARGETS}
)
rclcpp_components_register_nodes(listener_component "my_composition::Listener")

# 手动组合可执行文件
add_executable(manual_composition src/manual_composition.cpp)
target_link_libraries(manual_composition
  PRIVATE
    rclcpp::rclcpp
    rclcpp_components::component          # 新增：包含 talker_component.cpp 需要它
    ${std_msgs_TARGETS}
)

# 动态加载组合可执行文件
add_executable(dlopen_composition src/dlopen_composition.cpp)
target_link_libraries(dlopen_composition
  PRIVATE
    rclcpp::rclcpp
    rclcpp_components::component
    composition_interfaces::composition_interfaces   # 新增
    class_loader::class_loader
    ${std_msgs_TARGETS}
)

install(TARGETS
  talker_component listener_component
  manual_composition dlopen_composition
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION lib/${PROJECT_NAME}
)