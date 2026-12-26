#include "rclcpp/rclcpp.hpp"
#include "talker_component.cpp"
#include "listener_component.cpp"

int main(int argc, char * argv[])
{
  rclcpp::init(argc, argv);

  rclcpp::NodeOptions options;
  options.use_intra_process_comms(true);   // 开启进程内通信

  auto talker = std::make_shared<my_composition::Talker>(options);
  auto listener = std::make_shared<my_composition::Listener>(options);

  rclcpp::executors::MultiThreadedExecutor executor;
  executor.add_node(talker);
  executor.add_node(listener);
  executor.spin();

  rclcpp::shutdown();
  return 0;
}