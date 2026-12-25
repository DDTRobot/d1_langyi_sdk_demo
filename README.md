
​D1-朗毅控制演示


## 方式一：从源码构建

```bash
git clone <repo-url>
cd D1_langyi_sdk_demo
colcon build
```

构建完成后启动：

```bash
bash start_D1.sh
```

## 方式二：deb 包安装

从仓库根目录下载 `d1-langyi-sdk_2.0.0+20261225-1_arm64.deb`，然后在机器人上执行：

```bash
sudo dpkg -i d1-langyi-sdk_2.0.0+20261225-1_arm64.deb
```

安装完成后服务可手动启动，项目文件部署至 `/opt/d1_langyi_sdk_demo/`。

查看服务状态：

```bash
systemctl status d1_receiver.service
```

卸载：

```bash
sudo dpkg -r d1-langyi-sdk
```

如需自行打包 deb：

```bash
bash build_deb.sh
```

# 下电时间配置

修改`/opt/d1_ros2/share/ddt_bringup/config/params.yaml`
```
....
battery_shutdown_delay: 5 //默认是:5s  在跟导航塔配合使用时，为了让导航塔比主机先关机，需要将参数改成:96s
```
注意：* 遥控器`robot_shuntDown`按钮触发下电
