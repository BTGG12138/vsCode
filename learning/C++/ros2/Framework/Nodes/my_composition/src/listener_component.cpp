#include "rclcpp/rclcpp.hpp"
#include "std_msgs/msg/string.hpp"
#include "rclcpp_components/register_node_macro.hpp"

namespace my_composition {

class Listener : public rclcpp::Node {
public:
  explicit Listener(const rclcpp::NodeOptions & options)
  : Node("listener", options)
  {
    subscription_ = create_subscription<std_msgs::msg::String>(
      "chatter", 10,
      [this](const std_msgs::msg::String::SharedPtr msg) {
        RCLCPP_INFO(get_logger(), "I heard: '%s'", msg->data.c_str());
      });
  }

private:
  rclcpp::Subscription<std_msgs::msg::String>::SharedPtr subscription_;
};

}  // namespace my_composition

RCLCPP_COMPONENTS_REGISTER_NODE(my_composition::Listener)