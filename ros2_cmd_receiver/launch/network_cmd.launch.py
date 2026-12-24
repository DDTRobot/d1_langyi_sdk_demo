#!/usr/bin/python3

import os
from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch_ros.actions import Node

d1_namespace = 'd1'

unique_id_file = '/proc/device-tree/serial-number'
try:
    with open(unique_id_file, 'r') as file:
        unique_id = file.read().strip()
        unique_id = unique_id.replace('\x00', '')[6:]
        d1_namespace = 'd1' + unique_id
except FileNotFoundError:
    d1_namespace = 'd1'
except Exception:
    d1_namespace = 'd1'


def generate_launch_description():
    config = os.path.join(
        get_package_share_directory('ros2_cmd_receiver'),
        'config',
        'param.yaml'
    )
    default_config = os.path.join(
        get_package_share_directory('shutdown_node'),
        'config',
        'shutdown.yaml'
    )   
    return LaunchDescription([
        Node(
            package='ros2_cmd_receiver',
            executable='network_cmd_node',
            name='network_cmd_node',
            namespace=d1_namespace,
            output='screen',
            parameters=[config]
            )
        ,

        Node(
            package='shutdown_node',
            executable='shutdown_node',
            name='shutdown_node',
            namespace=d1_namespace,
            output='screen',
            arguments=['--config', default_config]
        )
    ])
