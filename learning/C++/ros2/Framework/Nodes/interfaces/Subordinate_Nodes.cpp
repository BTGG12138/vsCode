#include <chrono>
#include <memory>
#include <string>

#include "rclcpp/rclcpp.hpp"
#include "std_msgs/msg/string.hpp"

using namespace std::chrono_literals;

class RobotSystemNode : public rclcpp::Node
{
public:
  RobotSystemNode()
  : Node("robot_system", "robot")
  {
    // Create subordinate nodes for distinct subsystems
    imu_subnode_ = this->create_sub_node("imu");
    camera_subnode_ = this->create_sub_node("camera");

    RCLCPP_INFO(
      this->get_logger(),
      "Parent node namespace: %s, effective: %s",
      this->get_namespace(),
      this->get_effective_namespace().c_str());

    RCLCPP_INFO(
      this->get_logger(),
      "IMU sub-node sub_ns: %s, effective: %s",
      imu_subnode_->get_sub_namespace().c_str(),
      imu_subnode_->get_effective_namespace().c_str());

    RCLCPP_INFO(
      this->get_logger(),
      "Camera sub-node sub_ns: %s, effective: %s",
      camera_subnode_->get_sub_namespace().c_str(),
      camera_subnode_->get_effective_namespace().c_str());

    // Create publishers via subordinate nodes using relative topic names
    // Resolved topics will be /robot/imu/data and /robot/camera/status
    imu_pub_ = imu_subnode_->create_publisher<std_msgs::msg::String>("data", 10);
    camera_pub_ = camera_subnode_->create_publisher<std_msgs::msg::String>("status", 10);

    timer_ = this->create_wall_timer(
      1000ms, std::bind(&RobotSystemNode::publish_data, this));
  }

private:
  void publish_data()
  {
    auto imu_msg = std_msgs::msg::String();
    imu_msg.data = "imu_ok";
    imu_pub_->publish(imu_msg);

    auto cam_msg = std_msgs::msg::String();
    cam_msg.data = "camera_streaming";
    camera_pub_->publish(cam_msg);
  }

  rclcpp::Node::SharedPtr imu_subnode_;
  rclcpp::Node::SharedPtr camera_subnode_;
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr imu_pub_;
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr camera_pub_;
  rclcpp::TimerBase::SharedPtr timer_;
};

int main(int argc, char * argv[])
{
  rclcpp::init(argc, argv);
  auto node = std::make_shared<RobotSystemNode>();
  rclcpp::spin(node);
  rclcpp::shutdown();
  return 0;
}