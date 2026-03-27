# iso 目录说明

默认 Android 安装镜像路径：

- `android-x86_64-9.0-r2.iso`

下载：

```bash
make download
```

离线时，手动把官方 ISO 放到本目录，文件名保持不变。

仓库里的 `aosp_arm64-*.zip` 不是当前 x86_64 QEMU 流程可直接安装的完整 ISO，默认启动脚本不会使用。
