#include <memory>
#include <string>
#include <vector>

#include "class_loader/class_loader.hpp"
#include "rclcpp/rclcpp.hpp"
#include "rclcpp_components/node_factory.hpp"

int main(int argc, char * argv[])
{
  rclcpp::init(argc, argv);

  rclcpp::NodeOptions options;
  options.use_intra_process_comms(true);

  rclcpp::executors::MultiThreadedExecutor executor;
  std::vector<rclcpp_components::NodeInstanceWrapper> node_wrappers;
  std::vector<std::shared_ptr<class_loader::ClassLoader>> loaders;

  for (int i = 1; i < argc; ++i) {
    auto loader = std::make_shared<class_loader::ClassLoader>(argv[i]);
    loaders.push_back(loader);

    auto classes = loader->getAvailableClasses<rclcpp_components::NodeFactory>();
    for (const auto & c : classes) {
      auto factory = loader->createInstance<rclcpp_components::NodeFactory>(c);
      auto wrapper = factory->create_node_instance(options);
      auto node_base = wrapper.get_node_base_interface();  // 关键修正
      executor.add_node(node_base);
      node_wrappers.push_back(wrapper);
    }
  }

  executor.spin();
  rclcpp::shutdown();
  return 0;
}