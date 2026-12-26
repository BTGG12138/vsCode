from launch import LaunchDescription
from launch_ros.actions import ComposableNodeContainer
from launch_ros.descriptions import ComposableNode

def generate_launch_description():
    container = ComposableNodeContainer(
        name='my_container',
        namespace='',
        package='rclcpp_components',
        executable='component_container_mt',   # 多线程容器
        composable_node_descriptions=[
            ComposableNode(
                package='my_composition',
                plugin='my_composition::Talker',
                name='talker',
                extra_arguments=[{'use_intra_process_comms': True}]   # 进程内通信
            ),
            ComposableNode(
                package='my_composition',
                plugin='my_composition::Listener',
                name='listener',
                extra_arguments=[{'use_intra_process_comms': True}]
            ),
        ],
        output='screen',
    )
    return LaunchDescription([container])