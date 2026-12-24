# 功能描述
* 遥控器`robot_shuntDown`按钮触发下电,给朗毅导航塔下发软电指令

# 依赖
1、给D1 的`eth0`网卡配置固定ip地址

```
https://github.com/DDTRobot/TowerNetworkManager.git
cd TowerNetworkManager
chmod 777 install.sh
sudo ./install.sh
```
现在您已经拔下并重新插上了以太网线，应该可以看到 eth0 自动分配了 IP 地址 192.168.19.90，并且可以 ping 通通信塔上的默认 IP 地址 192.168.19.101。

2、修改`/opt/d1_ros2/share/ddt_bringup/config/params.yaml`
```
....
battery_shutdown_delay: 5 //默认是:5s  在跟导航塔配合使用时，为了让导航塔比主机先关机，需要将参数改成:96s
```

# 构建
```
cd shuntDown_node
colcon build
source install/setup.bash
ros2 launch shuntdown_node shuntdown.launch.py
```
# 参数shuntdown.yaml
```
enabled: false  //功能开启
ip: 192.168.19.101 //导航塔ip 地址
port: 8899   //端口号
method: GET
topic: emergency_event
message_type: ddt_msgs/msg/Emergency
cooldown_sec: 60
trigger_quiet_sec: 3
```

