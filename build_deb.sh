#!/bin/bash
# build_deb.sh — 在 Linux 上运行，将 d1_langyi_sdk_demo 打包为 .deb
set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
STAGING="${SCRIPT_DIR}/debian"
CONTROL_FILE="${STAGING}/DEBIAN/control"

control_field() {
  awk -v field="$1:" '$1 == field {print $2; exit}' "${CONTROL_FILE}"
}

PKG_NAME="$(control_field Package)"
VERSION="$(control_field Version)"
ARCH="$(control_field Architecture)"
if [[ -z "$PKG_NAME" || -z "$VERSION" || -z "$ARCH" ]]; then
  echo "control 文件缺少 Package、Version 或 Architecture" >&2
  exit 1
fi
dpkg --validate-version "$VERSION"
DEB_NAME="${PKG_NAME}_${VERSION}_${ARCH}.deb"

INSTALL_DIR="${STAGING}/opt/d1_langyi_sdk_demo"
SYSTEMD_DIR="${STAGING}/etc/systemd/system"
NETWORK_DIR="${STAGING}/etc/systemd/network"

echo "=== 编译工作空间 (colcon build) ==="
source /opt/d1_ros2/namespace.sh
cd "${SCRIPT_DIR}"
colcon build

echo "=== 清理旧的 staging 目录内容 ==="
rm -rf "${INSTALL_DIR}" "${SYSTEMD_DIR}" "${NETWORK_DIR}"
mkdir -p "${INSTALL_DIR}"
mkdir -p "${SYSTEMD_DIR}"
mkdir -p "${NETWORK_DIR}"

echo "=== 复制 service 文件 ==="
cp "${SCRIPT_DIR}/d1_receiver.service" "${SYSTEMD_DIR}/d1_receiver.service"

echo "=== 复制网络配置 ==="
cp "${SCRIPT_DIR}/10-eth0-static.network" "${NETWORK_DIR}/10-eth0-static.network"

echo "=== 复制项目文件 ==="
# 复制运行时必要文件，排除 debian 打包目录本身、git、log
rsync -a \
  --exclude='.git' \
  --exclude='log/' \
  --exclude='debian/' \
  --exclude='*.deb' \
  --exclude='build_deb.sh' \
  "${SCRIPT_DIR}/" "${INSTALL_DIR}/"

echo "=== 设置脚本权限 ==="
chmod 755 "${STAGING}/DEBIAN"
chmod 644 "${STAGING}/DEBIAN/control"
chmod 755 "${STAGING}/DEBIAN/postinst"
chmod 755 "${STAGING}/DEBIAN/prerm"

echo "=== 构建 .deb ==="
dpkg-deb --build "${STAGING}" "${SCRIPT_DIR}/${DEB_NAME}"

echo ""
echo "打包完成: ${SCRIPT_DIR}/${DEB_NAME}"
echo ""
echo "安装方式:"
echo "  sudo dpkg -i ${DEB_NAME}"
echo ""
echo "卸载方式:"
echo "  sudo dpkg -r ${PKG_NAME}"
