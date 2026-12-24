// example for client
// g++ -o test_main client_example.cpp client.h  -lpthread

#include <rclcpp/rclcpp.hpp>
#include <geometry_msgs/msg/twist.hpp>
#include <iostream>
#include "ros2_cmd_receiver/client.h"  // 包含头文件库

rclcpp::Publisher<geometry_msgs::msg::Twist>::SharedPtr cmd_pub;
bool running_ = true;
// 命令回调函数
void commandCallback(const UDPCmdVel::CmdDataStruct& cmd) {
    // std::cout << "收到速度指令:" << std::endl
    //           << "  线速度: x=" << cmd.linear_x 
    //           << ", y=" << cmd.linear_y 
    //           << ", z=" << cmd.linear_z << std::endl
    //           << "  角速度: x=" << cmd.angular_x 
    //           << ", y=" << cmd.angular_y 
    //           << ", z=" << cmd.angular_z << std::endl;
              // 发布速度指令
    geometry_msgs::msg::Twist twist;
    twist.linear.x = cmd.linear_x;
    twist.linear.y = cmd.linear_y;
    twist.linear.z = cmd.linear_z;
    twist.angular.x = cmd.angular_x;
    twist.angular.y = cmd.angular_y;
    twist.angular.z = cmd.angular_z;
    cmd_pub->publish(twist);
}

// 错误回调函数
void errorCallback(const std::string& error_msg) {
    std::cerr << "recv wrong: " << error_msg << std::endl;
}

void handle_signal(int signum) {
    running_ = false;
}

int main(int argc, char** argv) {
    // 初始化ROS节点
    rclcpp::init(argc, argv);
    auto nh = std::make_shared<rclcpp::Node>("ros2_cmd_receiver_node");
    cmd_pub = nh->create_publisher<geometry_msgs::msg::Twist>("user_cmd_vel", 1);

    // 获取参数（可选）
    std::string server_ip;
    int server_port, client_port;
    
    server_ip = "192.168.0.0";
    server_port = 8888;
    client_port = 9999;

    // 创建接收器实例
    UDPCmdVel::Receiver receiver(server_ip, server_port, client_port);

    // 启动接收器
    if (receiver.start(commandCallback, errorCallback)) {
        std::cout << "UDP started, waiting data..." << std::endl;
        while (running_)
        {
            rclcpp::spin_some(nh);
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        
    } else {
        std::cerr << "cannot starte UDP receiver!" << std::endl;
        return 1;
    }

    return 0;
}
