# hplip-lj-reverse

对 HP 闭源打印插件 `lj-x86_64.so`（hplip-plugin 3.26.10）的源码级逆向重建，用于在 Linux 上驱动 HP LaserJet M1136 MFP 等使用 JetReady 协议的机型。

- `lj_reverse.c`：根据官方二进制逐函数反汇编还原的 5 个导出函数：
  - `hp_init_lib`
  - `hpOutputBie`
  - `hp_encode_bits_to_jbig`
  - `write_comp_byte`
  - `HPJetReadyCompress`
- `hpjbig_wrapper.h`：HP 公开的 `hpjbig` 头文件中的数据结构定义。
- `jbigkit-2.0/`：原插件内嵌的 JBIG-KIT 2.0 源码（Markus Kuhn，GPL）。
- `verify.py`：与原版官方插件的逐字节差分测试。

## 构建

```bash
make
```

生成 `lj-x86_64.so`，不依赖系统 `libjbig`，导出符号与原版一致。

## 验证

将官方插件解包到 `/tmp/hp-plugin-extract/lj-x86_64.so`（或把路径作为参数传入）：

```bash
make check
# 或
python3 verify.py /path/to/official/lj-x86_64.so ./lj-x86_64.so
```

测试覆盖 `HPJetReadyCompress`（宽度 1–1024、长 run、随机/纯色图像、NULL 输入）、`hp_encode_bits_to_jbig`、`hp_init_lib`、`write_comp_byte` 与 `hpOutputBie`，结果与原版逐字节一致。

## 安装

备份原插件后替换（需要 root）：

```bash
sudo cp /usr/share/hplip/prnt/plugins/lj-x86_64.so /usr/share/hplip/prnt/plugins/lj-x86_64.so.bak
sudo cp lj-x86_64.so /usr/share/hplip/prnt/plugins/lj-x86_64.so
sudo chmod 755 /usr/share/hplip/prnt/plugins/lj-x86_64.so
sudo systemctl restart cups
```

已在 HP LaserJet M1136 MFP（CUPS 队列 `HP-M1136`，hpcups 驱动）上实际打印测试页成功。

## 说明

- 原版插件内嵌 JBIG-KIT 2.0，本仓库直接使用相同版本源码静态编译，因此行为与符号表与原版一致。
- 唯一已知差异：`jbg_version` 字符串中的授权码（原版为 HP 的商业授权码，本仓库为 `GPL`）。
- 本仓库不包含 HP 的二进制文件；`reference/` 已加入 `.gitignore`。
- 仅用于互操作性研究与个人使用，请遵守所在地法律及 HP 的许可条款。
