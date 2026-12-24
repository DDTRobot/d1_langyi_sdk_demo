import os
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration, PathJoinSubstitution
from launch_ros.actions import Node
from launch_ros.substitutions import FindPackageShare


def generate_launch_description():
    default_config = PathJoinSubstitution([
        FindPackageShare('shutdown_node'), 'config', 'shutdown.yaml'
    ])
        
    namespace = os.environ.get("ROBOT_NS", "")
    return LaunchDescription([
        DeclareLaunchArgument('config', default_value=default_config),
        Node(package='shutdown_node', executable='shutdown_node', output='screen',namespace = namespace,
             arguments=['--config', LaunchConfiguration('config')]),
    ])
