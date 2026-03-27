# iso 目录说明

项目默认会在这里查找 Android 安装镜像：

- `android-x86_64-9.0-r2.iso`

推荐通过项目脚本下载：

```bash
make download
```

如果当前环境无法联网，也可以手动把官方 ISO 放到本目录，文件名保持不变即可。

当前仓库里已有的 `aosp_arm64-*.zip` 不是可直接给 QEMU x86_64 安装的完整 ISO，因此默认不会被启动脚本使用。
