cmake_minimum_required(VERSION 3.16)
project(mecha2027_vision CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(ament_cmake REQUIRED)
find_package(OpenCV REQUIRED)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(robomini_interfaces REQUIRED)

# 核心算法（离线工具 + ROS 节点共用）
add_library(rune_core STATIC
  src/rune_detect.cpp
  src/pose_solve.cpp
)
target_include_directories(rune_core PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  ${OpenCV_INCLUDE_DIRS}
)
target_link_libraries(rune_core PUBLIC ${OpenCV_LIBS})
target_compile_options(rune_core PRIVATE -O2 -Wall -Wextra)

# 离线工具：读一张图 → 位姿 + 转角 + 标注图
add_executable(detect_pose src/offline_main.cpp)
target_link_libraries(detect_pose rune_core ${OpenCV_LIBS})

# ROS 2 自瞄节点：相机 → 检测 → PnP → 弹道 → 云台/开火
add_executable(aimbot_node src/aimbot_node.cpp)
target_link_libraries(aimbot_node rune_core ${OpenCV_LIBS})
ament_target_dependencies(aimbot_node rclcpp sensor_msgs robomini_interfaces)

install(TARGETS detect_pose aimbot_node
  RUNTIME DESTINATION lib/${PROJECT_NAME})

ament_package()
