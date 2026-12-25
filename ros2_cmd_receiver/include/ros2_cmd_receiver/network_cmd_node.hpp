#ifndef NETWORK_CMD_NODE_HPP
#define NETWORK_CMD_NODE_HPP

#include "d1_utils/topic_names.hpp"
#include "ddt_msgs/msg/user_command.hpp"
#include "ros2_cmd_receiver/client.h"
#include "rclcpp/rclcpp.hpp"
#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <optional>
#include <string>

class NetworkCmdNode : public rclcpp::Node {
public:
  explicit NetworkCmdNode(const rclcpp::NodeOptions &options);
  ~NetworkCmdNode();

private:
  void onVelocityReceived(const UDPCmdVel::CmdDataStruct &cmd);
  void onReceiverError(const std::string &error_msg);
  void onRawPacketReceived(int bytes, const std::string &sender_ip);
  void controlTimerCallback();
  void updatePose(double pitch_deg, double roll_deg);
  double clampVelocity(double value, double max_abs) const;
  void localUserCommandCallback(const ddt_msgs::msg::UserCommand::SharedPtr msg);

  rclcpp::Publisher<ddt_msgs::msg::UserCommand>::SharedPtr user_command_publisher_;
  rclcpp::TimerBase::SharedPtr timer_;
  rclcpp::Subscription<ddt_msgs::msg::UserCommand>::SharedPtr local_user_cmd_sub_;
  bool has_local_command_{false};
 
  std::chrono::time_point<std::chrono::steady_clock> last_local_cmd_time_;
  const std::chrono::milliseconds local_cmd_timeout_{100}; // 100ms超时
  
  ddt_msgs::msg::UserCommand local_command_;

  std::unique_ptr<UDPCmdVel::Receiver> udp_receiver_;
  ddt_msgs::msg::UserCommand current_command_;
  std::optional<std::chrono::steady_clock::time_point> last_udp_cmd_time_;
  std::chrono::milliseconds udp_cmd_timeout_;
  std::string current_fsm_state_;

  std::atomic<bool> running_;
  std::mutex control_mutex_;

  double max_linear_vel_;
  double max_angular_vel_;

  std::atomic<uint64_t> raw_packet_count_{0};
  std::atomic<uint64_t> valid_cmd_count_{0};
  rclcpp::Time last_cmd_log_time_;
  rclcpp::Time last_error_log_time_;
  
};

#endif // NETWORK_CMD_NODE_HPP