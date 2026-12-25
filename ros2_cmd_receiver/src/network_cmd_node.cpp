#include "ros2_cmd_receiver/network_cmd_node.hpp"
#include "d1_utils/d1_utils.hpp"
#include <algorithm>
#include <stdexcept>

NetworkCmdNode::NetworkCmdNode(const rclcpp::NodeOptions &options)
    : Node("network_cmd_node", options), running_(true) {
  // 声明参数，默认值从配置文件读取
  this->declare_parameter("server_ip", "192.168.19.101"); // 修改默认值为实际IP
  this->declare_parameter("server_port", 8888);
  this->declare_parameter("client_port", 9999);
  this->declare_parameter("fsm_mode", "loco");
  this->declare_parameter("max_linear_velocity", 2.0);
  this->declare_parameter("max_angular_velocity", 1.0);
  const auto udp_timeout_ms =
      this->declare_parameter<int64_t>("udp_cmd_timeout_ms", 300);
  if (udp_timeout_ms <= 0) {
    throw std::invalid_argument("udp_cmd_timeout_ms must be positive");
  }
  udp_cmd_timeout_ = std::chrono::milliseconds(udp_timeout_ms);

  // 读取参数值
  std::string server_ip;
  int server_port = 0;
  int client_port = 0;
  this->get_parameter("server_ip", server_ip);
  this->get_parameter("server_port", server_port);
  this->get_parameter("client_port", client_port);
  this->get_parameter("fsm_mode", current_fsm_state_);
  this->get_parameter("max_linear_velocity", max_linear_vel_);
  this->get_parameter("max_angular_velocity", max_angular_vel_);

  // 创建UDP接收器
  udp_receiver_ = std::make_unique<UDPCmdVel::Receiver>(server_ip, server_port,
                                                        client_port);

  // 打印节点信息
  RCLCPP_INFO(this->get_logger(),
              "Network velocity control node started (UDP port %d -> %s)",
              client_port, ros_topic::user_command.c_str());
  RCLCPP_INFO(this->get_logger(), "FSM mode: %s", current_fsm_state_.c_str());
  RCLCPP_INFO(this->get_logger(), "Velocity limits: linear=%.2f, angular=%.2f",
              max_linear_vel_, max_angular_vel_);

  // 创建发布者
  user_command_publisher_ = this->create_publisher<ddt_msgs::msg::UserCommand>(
      ros_topic::user_command,
      rclcpp::QoS(rclcpp::KeepLast(10))
          .durability(RMW_QOS_POLICY_DURABILITY_TRANSIENT_LOCAL));
  local_user_cmd_sub_ = this->create_subscription<ddt_msgs::msg::UserCommand>(
      "/command/user_command", rclcpp::QoS(1),
      std::bind(&NetworkCmdNode::localUserCommandCallback, this,
                std::placeholders::_1));
  RCLCPP_INFO(this->get_logger(), "Subscribed topic: /command/user_command");
  // 初始化当前命令
  current_command_.twist.linear.x = 0.0;
  current_command_.twist.linear.y = 0.0;
  current_command_.twist.linear.z = 0.0;
  current_command_.twist.angular.x = 0.0;
  current_command_.twist.angular.y = 0.0;
  current_command_.twist.angular.z = 0.0;
  updatePose(0.0, 0.0);

  // 打印UDP监听信息
  RCLCPP_INFO(this->get_logger(),
              "Listening UDP on 0.0.0.0:%d (send cmd_vel packets here)",
              client_port);
  RCLCPP_INFO(this->get_logger(),
              "Heartbeat target: %s:%d (set server_ip to your PC IP)",
              server_ip.c_str(), server_port);

  // 设置回调函数
  auto cmd_callback = [this](const UDPCmdVel::CmdDataStruct &cmd) {
    this->onVelocityReceived(cmd);
  };
  auto error_callback = [this](const std::string &error_msg) {
    this->onReceiverError(error_msg);
  };
  auto activity_callback = [this](int bytes, const std::string &sender_ip) {
    this->onRawPacketReceived(bytes, sender_ip);
  };

  // 启动UDP接收器
  if (!udp_receiver_->start(cmd_callback, error_callback, activity_callback)) {
    RCLCPP_FATAL(this->get_logger(), "Failed to start UDP velocity receiver");
    throw std::runtime_error("UDP receiver start failed");
  }

  // 初始化日志时间戳
  last_cmd_log_time_ = this->get_clock()->now();
  last_error_log_time_ = this->get_clock()->now();

  // 创建定时器（20 Hz 控制循环）
  auto period = std::chrono::duration<double>(0.05);
  timer_ = this->create_wall_timer(
      period, std::bind(&NetworkCmdNode::controlTimerCallback, this));
}

NetworkCmdNode::~NetworkCmdNode() {
  running_ = false;
  udp_receiver_->stop();
  RCLCPP_INFO(this->get_logger(), "Network command node shutting down.");
}

void NetworkCmdNode::localUserCommandCallback(
    const ddt_msgs::msg::UserCommand::SharedPtr msg) {
  std::lock_guard<std::mutex> lock(control_mutex_);
  local_command_ = *msg;
  has_local_command_ = true;
  last_local_cmd_time_ = std::chrono::steady_clock::now(); // 更新时间戳
}

void NetworkCmdNode::onVelocityReceived(const UDPCmdVel::CmdDataStruct &cmd) {
  std::lock_guard<std::mutex> lock(control_mutex_);

  // 限幅并更新速度命令
  current_command_.twist.linear.x =
      clampVelocity(cmd.linear_x, max_linear_vel_);
  current_command_.twist.linear.y =
      clampVelocity(cmd.linear_y, max_linear_vel_);
  current_command_.twist.linear.z =
      clampVelocity(cmd.linear_z, max_linear_vel_);
  current_command_.twist.angular.x =
      clampVelocity(cmd.angular_x, max_angular_vel_);
  current_command_.twist.angular.y =
      clampVelocity(cmd.angular_y, max_angular_vel_);
  current_command_.twist.angular.z =
      clampVelocity(cmd.angular_z, max_angular_vel_);

  last_udp_cmd_time_ = std::chrono::steady_clock::now();

  // 统计有效命令
  valid_cmd_count_++;
  const auto now = this->get_clock()->now();
  if ((now - last_cmd_log_time_).seconds() >= 1.0) {
    last_cmd_log_time_ = now;
    RCLCPP_INFO(this->get_logger(),
                "Received cmd_vel #%llu from %s: vx=%.2f vy=%.2f wz=%.2f "
                "(raw_packets=%llu)",
                static_cast<unsigned long long>(valid_cmd_count_.load()), "UDP",
                cmd.linear_x, cmd.linear_y, cmd.angular_z,
                static_cast<unsigned long long>(raw_packet_count_.load()));
  }
}

void NetworkCmdNode::onRawPacketReceived(int bytes,
                                         const std::string &sender_ip) {
  raw_packet_count_++;
  if (valid_cmd_count_ == 0) {
    RCLCPP_WARN_THROTTLE(this->get_logger(), *this->get_clock(), 2000,
                         "Got UDP %d bytes from %s but no valid cmd_vel yet "
                         "(check packet format/CRC)",
                         bytes, sender_ip.c_str());
  }
}

void NetworkCmdNode::onReceiverError(const std::string &error_msg) {
  const auto now = this->get_clock()->now();
  if ((now - last_error_log_time_).seconds() >= 1.0) {
    last_error_log_time_ = now;
    RCLCPP_WARN(this->get_logger(), "UDP parse error: %s", error_msg.c_str());
  }
}

void NetworkCmdNode::controlTimerCallback() {
  std::lock_guard<std::mutex> lock(control_mutex_);
  const auto now = std::chrono::steady_clock::now();
  // 检查本地命令是否超时
  if (has_local_command_) {
    if ((now - last_local_cmd_time_) > local_cmd_timeout_) {
      has_local_command_ = false;
      RCLCPP_DEBUG(this->get_logger(),
                   "Local command timeout");
    }
  }
  const bool udp_command_fresh =
      last_udp_cmd_time_ && now - *last_udp_cmd_time_ < udp_cmd_timeout_;
  // 创建并发布UserCommand消息
  auto cmd_msg = std::make_unique<ddt_msgs::msg::UserCommand>();

  if (has_local_command_) {
    // 未超时的本地指令优先
    cmd_msg->twist = local_command_.twist;
    cmd_msg->pose = local_command_.pose;
    cmd_msg->fsm_mode = local_command_.fsm_mode;
  } else if (udp_command_fresh) {
    cmd_msg->twist = current_command_.twist;
    cmd_msg->pose = current_command_.pose;
    cmd_msg->fsm_mode = current_fsm_state_;
  } else {
    // 没有未超时的指令，输出零速度
    cmd_msg->twist = geometry_msgs::msg::Twist();
    cmd_msg->pose = geometry_msgs::msg::Pose();
    cmd_msg->fsm_mode = current_fsm_state_;
  }
  cmd_msg->header.stamp = this->get_clock()->now();
  cmd_msg->header.frame_id = "network_cmd";

  user_command_publisher_->publish(std::move(cmd_msg));
}

void NetworkCmdNode::updatePose(double pitch_deg, double roll_deg) {
  // 将俯仰角和横滚角转换为四元数姿态
  auto pitch_cmd = d1_utils::pitchToQuaternion(pitch_deg);
  auto roll_cmd = d1_utils::rollToQuaternion(roll_deg);
  auto body_pose = d1_utils::multiplyQuaternions(pitch_cmd, roll_cmd);

  current_command_.pose.position.x = body_pose.x;
  current_command_.pose.position.y = body_pose.y;
  current_command_.pose.position.z = body_pose.z;
  current_command_.pose.orientation.w = body_pose.w;
}

double NetworkCmdNode::clampVelocity(double value, double max_abs) const {
  if (max_abs <= 0.0) {
    return value;
  }
  return std::max(-max_abs, std::min(max_abs, value));
}