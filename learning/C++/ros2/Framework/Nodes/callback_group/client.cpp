/*
原因在于定时回调和客户端使用的是同一个互斥回调组（节点的默认设置）。当服务调用完成后，
客户端将其回调组传递给 Future 对象（在 Python 版本中隐藏在调用方法内），需要执行 Future 的回调，
服务调用的结果才能获得。但由于这个完成回调和计时器回调属于同一个互斥组，且计时器回调仍在执行（等待服务调用结果），
完成回调永远无法执行。卡住的计时器回调还会阻止其他对自身的执行，因此计时器不会第二次触发。
*/
#include <chrono>
#include <memory>
#include "rclcpp/rclcpp.hpp"
#include "std_srvs/srv/empty.hpp"

using namespace std::chrono_literals;

namespace cb_group_demo
{
class DemoNode : public rclcpp::Node
{
public:
    DemoNode() : Node("client_node")
    {
        client_cb_group_ = this->create_callback_group(rclcpp::CallbackGroupType::MutuallyExclusive);
        timer_cb_group_ = this->create_callback_group(rclcpp::CallbackGroupType::MutuallyExclusive);
        client_ptr_ = this->create_client<std_srvs::srv::Empty>("test_service", rclcpp::ServicesQoS(),
                                                                client_cb_group_);

        auto timer_callback = [this](){
            RCLCPP_INFO(this->get_logger(), "Sending request");
            auto request = std::make_shared<std_srvs::srv::Empty::Request>();
            auto result_future = client_ptr_->async_send_request(request);
            std::future_status status = result_future.wait_for(10s);  // timeout to guarantee a graceful finish
            if (status == std::future_status::ready) {
                RCLCPP_INFO(this->get_logger(), "Received response");
            }
        };

        timer_ptr_ = this->create_wall_timer(1s, timer_callback, timer_cb_group_);
    }

private:
    rclcpp::CallbackGroup::SharedPtr client_cb_group_;
    rclcpp::CallbackGroup::SharedPtr timer_cb_group_;
    rclcpp::Client<std_srvs::srv::Empty>::SharedPtr client_ptr_;
    rclcpp::TimerBase::SharedPtr timer_ptr_;

};  // class DemoNode
}   // namespace cb_group_demo

int main(int argc, char* argv[])
{
    rclcpp::init(argc, argv);
    auto client_node = std::make_shared<cb_group_demo::DemoNode>();
    rclcpp::executors::MultiThreadedExecutor executor;
    executor.add_node(client_node);

    RCLCPP_INFO(client_node->get_logger(), "Starting client node, shut down with CTRL-C");
    executor.spin();
    RCLCPP_INFO(client_node->get_logger(), "Keyboard interrupt, shutting down.\n");

    rclcpp::shutdown();
    return 0;
}