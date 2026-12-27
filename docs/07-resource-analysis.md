# 07 资源提取报告

## 1. 资源总览

| 资源 | 大小 | 文件偏移 | VMA | SHA-256 | 说明 |
|---|---|---|---|---|---|
| Web 单页 `index.html` | 25,495 | 0x24EF4 | 0x3C0F4EF4 | `ce01ed40a483e736fb196697a2c0d5072fbf272544eaddb94635737cd4498b6c` | HTML + 内联 CSS/JS，UTF-8，含中文 |
| 激活公钥 `activation_public_key.pem` | 179 | 0x2B290 | 0x3C0FB290 | `9731b64fb975c2a8d6228536b11d04efa6e7b735d6fb3ce3936ca19ab80aaf93` | ECDSA P-256 公钥（公开数据） |
| 面板初始化表 `panel_init.csv` | 118 条 | 0x24C28 | 0x3C0F4C28 | 见 MANIFEST | 每条 6 字节：cmd,len,data[4] |
| 协议名表 `protocols.csv` | 21 项 | 0x24A94 | 0x3C0F4A94 | 见 MANIFEST | 指针数组 + 字符串 |
| SW3566 bootstrap `sw3566_bootstrap.csv` | 41 步 | 代码 0x420104DC | — | 见 MANIFEST | 由反汇编恢复的写入序列 |
| 设置默认块 | 14 B | 0x24A84 | 0x3C0F4A84 | — | `02005a020001e001010101010101` |
| ASCII 字符串 | 7,776 条 | — | — | — | `analysis/metadata/strings_ascii.txt` |

原始固件 SHA-256：`bb250cc6df3f00e9d8bcb5cf60e2fd33d580158ba45f2e52a0bccaab7ee50997`。

## 2. 提取方法与校验

- Web 页面：在 DROM 中定位 `<!doctype html>`，按根路径处理函数的起止指针
  （0x3C0F4EF4 起，长度 = 0x3C0FB28C − 0x3C0F4EF4 = 25,496）截取。原固件把结尾的 `\0`
  也一起发送；资源文件去掉了该字节，长度 25,495。
- 公钥：根处理函数之后紧邻的 PEM，长度 0xB3=179，按字节原样保存。
- 面板表：循环边界为 0x3C0F4C28..0x3C0F4EEC，共 118 条 × 6 字节；逐条记录 VMA 与文件偏移。
- 协议表：0x3C0F4A94 起 21 个小端指针，逐个解析 C 字符串。
- 所有资源均与固件字节逐字节对应（测试脚本会再次比对 HTML 哈希与嵌入位置）。

## 3. 字符串特征

- 应用字符串集中在 DROM 0x15000–0x16700 区间，IDF/库字符串在其前后。
- 中文只出现在 Web 页面（内联 HTML），LCD 显示全部为 ASCII 格式串。
- 未发现：
  - PNG/JPEG/GIF/BMP 等图片签名；
  - 字体文件（TTF/OTF/WOFF）；
  - 音频（RIFF/WAV/MP3）；
  - ZIP/GZIP 压缩块；
  - SPIFFS/LittleFS/FAT 文件系统签名；
  - HTML/JSON 之外的嵌入式文档。
- LVGL 使用内置 Montserrat 字体（编译进库），不是独立资源文件。
- CJK“UTF-8 字符串”扫描得到的 2,663 条大多来自代码字节的误报，未作为资源；真正的中文仅在 HTML 内。

## 4. 敏感数据处理

- 固件内**未发现** Wi-Fi 密码、激活令牌、私钥或 API 密钥的明文（NVS 分区本来也不在 BIN 内）。
- 内嵌的是**公钥**，属于公开验证材料，保留在 `resources/` 与报告中。
- Web 页面中的 AP 默认密码 `12345678` 是出厂默认值，已在硬件/协议文档中注明。
- 报告中未写入任何可能用于伪造激活码的私钥材料（固件中也不存在私钥）。

## 5. 未提取/无法提取

| 项 | 原因 |
|---|---|
| NVS（Wi-Fi 凭据、激活状态） | 分区数据不在文件内 |
| SPIFFS `storage` | 分区数据不在文件内；应用也未挂载 |
| 原始 `/main` 源文件路径之外的工程文件 | 仅存在于构建机 |
| 面板厂商标识/型号字符串 | 固件只含初始化命令，不含型号 |
| 字体字模 | LVGL 内置，无独立文件；可从库版本重建 |

## 6. 复现命令

```bash
python analysis/scripts/parse_esp_image.py original/SW3566_v2_basic.merged.bin \
    --scan --dump analysis/segments
python tests/python/test_logic_model.py
```

`analysis/segments/` 与 `analysis/disassembly/segments/` 保存了按段拆分的原始字节，
可用于再次反汇编或对比。
