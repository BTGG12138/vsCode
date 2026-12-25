'''
On startup, it logs INFO with the initial battery level.
启动时，它会记录初始电量的 INFO。

Every 0.5 second, it logs DEBUG with the current reading and drains the battery by 5 %.
每 0.5 秒，它会记录一次 DEBUG 并记录当前读数，并消耗 5%的电池。

The first time the level reaches 30 % or below, it logs WARN.
当电平第一次达到或低于 30%时，它会记录 WARN。

The first time the level reaches 10 % or below, it logs ERROR.
当电平首次降至 10%或以下时 ，会记录错误。

When the level reaches 0 %, it logs FATAL, then the node shuts down and logs INFO on the way out.
当电平降到 0% 时，它会记录 FATAL， 然后节点关闭并在离开时记录 INFO。
'''

'''
ros2 pkg create --build-type ament_python --license Apache-2.0 battery_logging --dependencies rclpy
colcon build --packages-select battery_logging
source install/setup.bash
运行该节点时不进行日志级覆盖。这显示默认筛选器下显示的严重性。
ros2 run battery_logging battery_monitor
使用允许你查看其 DEBUG 消息而不同时打印内部库日志器的消息的参数运行 battery_monitor
ros2 run battery_logging battery_monitor --ros-args --log-level battery_monitor:=debug
设置全局日志级别以进行调试 ：
ros2 run battery_logging battery_monitor --ros-args --log-level debug
日志消息不限于终端。它们也发布在 /rosout 主题上，所以你可以用 Using rqt_console 在 GUI 中查看和筛选它们。
ros2 run rqt_console rqt_console
'''
import rclpy

from rclpy.node import Node

class BatteryMonitor(Node):

    def __init__(self):
        super().__init__('battery_monitor')
        self.level = 100
        self.warn_threshold = 30
        self.error_threshold = 10
        self.warned = False
        self.errored = False

        self.get_logger().info(
            f'Battery monitor started, initial level {self.level}%')
        self.timer = self.create_timer(0.5, self.timer_callback)

    def timer_callback(self):
        self.get_logger().debug(f'Battery level: {self.level}%')

        if self.level <= 0:
            self.get_logger().fatal(
                'Battery depleted, shutting down battery monitor')
            raise SystemExit

        if self.level <= self.error_threshold and not self.errored:
            self.get_logger().error(
                f'Battery critically low at {self.level}%, stop immediately')
            self.errored = True
        elif self.level <= self.warn_threshold and not self.warned:
            self.get_logger().warning(
                'Battery low, please return to dock')
            self.warned = True

        self.level -= 5


def main(args=None):
    rclpy.init(args=args)
    node = BatteryMonitor()
    try:
        rclpy.spin(node)
    except (SystemExit, KeyboardInterrupt):
        pass
    finally:
        node.get_logger().info('Battery monitor shutting down')
        node.destroy_node()
        if rclpy.ok():
            rclpy.shutdown()


if __name__ == '__main__':
    main()