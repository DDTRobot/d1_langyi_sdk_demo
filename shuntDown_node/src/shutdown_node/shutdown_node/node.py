"""D1 ROS 2 emergency event to external device shutdown bridge."""
import argparse
import http.client
from ipaddress import IPv4Address
from math import isfinite
from pathlib import Path
from time import monotonic

from ament_index_python.packages import get_package_share_directory
import rclpy
import yaml
from rclpy.node import Node
from rclpy.qos import QoSProfile, ReliabilityPolicy
from rclpy.utilities import remove_ros_args
from rosidl_runtime_py.utilities import get_message
from ddt_msgs.msg import Emergency


DEFAULT_CONFIG = Path(get_package_share_directory('shutdown_node')) / 'config' / 'shutdown.yaml'
SHUTDOWN_PATH = '/v1/system/shutdown'


def load_config(path):
    with open(path, encoding='utf-8') as stream:
        cfg = yaml.safe_load(stream)
    if not isinstance(cfg['enabled'], bool):
        raise ValueError('enabled must be true or false')
    cfg['ip'] = str(IPv4Address(cfg['ip']))
    if type(cfg['port']) is not int or not 1 <= cfg['port'] <= 65535:
        raise ValueError('port must be between 1 and 65535')
    if cfg['method'] not in ('GET', 'POST'):
        raise ValueError('method must be GET or POST')
    for key, default in (('cooldown_sec', 60), ('trigger_quiet_sec', 3)):
        value = cfg.setdefault(key, default)
        if type(value) not in (int, float) or not isfinite(value) or value <= 0:
            raise ValueError(f'{key} must be a finite number of seconds greater than zero')
    return cfg


def send_shutdown(cfg):
    conn = http.client.HTTPConnection(cfg['ip'], cfg['port'], timeout=1.0)
    try:
        conn.request(cfg['method'], SHUTDOWN_PATH)
        with conn.getresponse() as response:
            return response.status, response.getheader('Allow')
    finally:
        conn.close()


class ShutdownNode(Node):
    def __init__(self, cfg):
        super().__init__('d1_shutdown')
        self.cfg = cfg
        self.last_success = None
        self.last_trigger = None
        self.method_rejected = False
        if not cfg['enabled']:
            self.get_logger().info('Shutdown forwarding is disabled; no topic subscription created')
            return
        self.topic = self.resolve_topic_name(cfg['topic'])
        if cfg.get('message_type'):
            self.subscribe(cfg['message_type'])
        else:
            self.get_logger().info(f'Waiting to discover {self.topic}')
            self.discovery = self.create_timer(0.2, self.discover)

    def discover(self):
        types = dict(self.get_topic_names_and_types()).get(self.topic, [])
        if not types:
            return
        if len(types) != 1:
            raise RuntimeError(f'Multiple message types found for {self.topic}; set message_type in the configuration')
        self.subscribe(types[0])
        self.discovery.cancel()

    def subscribe(self, type_name):
        msg_type = get_message(type_name)
        if 'source' not in msg_type.get_fields_and_field_types():
            raise ValueError(f'{type_name} does not have a source field')
        qos = QoSProfile(depth=10, reliability=ReliabilityPolicy.BEST_EFFORT)
        self.create_subscription(msg_type, self.cfg['topic'], self.on_event, qos)
        self.get_logger().info(f'Subscribed to {self.topic} ({type_name})')

    def on_event(self, msg):
        if self.method_rejected:
            return
        if msg.source not in (Emergency.EMERGENCY_EVT4CRSF, Emergency.EMERGENCY_EVT4PMS, Emergency.EMERGENCY_EVT4BMS):
            return
        now = monotonic()
        previous_trigger = self.last_trigger
        self.last_trigger = now
        if self.last_success is not None and (
            now - self.last_success < self.cfg['cooldown_sec']
            or now - previous_trigger < self.cfg['trigger_quiet_sec']
        ):
            return
        self.get_logger().info(f'Sending shutdown request for source={msg.source}')
        try:
            status, allow = send_shutdown(self.cfg)
        except (OSError, http.client.HTTPException) as exc:
            self.get_logger().error(f'Shutdown request error: {exc}')
            return
        if status == 405:
            self.method_rejected = True
            self.get_logger().error(
                f"HTTP 405: {self.cfg['method']} {SHUTDOWN_PATH} is not allowed. "
                f"Allow: {allow or 'not provided'}. Requests are disabled until restart; "
                "verify the API method and configuration before restarting the node."
            )
        elif 200 <= status < 300:
            self.last_success = monotonic()
            self.get_logger().info(f'Shutdown request accepted: HTTP {status}')
        else:
            self.get_logger().error(f'Shutdown request failed: HTTP {status}')


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--config', type=Path, default=DEFAULT_CONFIG)
    args = parser.parse_args(remove_ros_args()[1:])
    cfg = load_config(args.config)
    rclpy.init()
    node = None
    try:
        node = ShutdownNode(cfg)
        rclpy.spin(node)
    except KeyboardInterrupt:
        pass
    finally:
        if node is not None:
            node.destroy_node()
        rclpy.try_shutdown()


if __name__ == '__main__':
    main()
