# MTT Project

这是一个简单的基于 TCP 的文件传输与远程命令执行项目，包含服务端与客户端程序。

## 目录结构

- `mtt_server.c` - 服务端实现
- `mtt_client.c` - 客户端实现
- `mtt_server` - 可能已编译的服务端二进制
- `mtt_client` - 可能已编译的客户端二进制
- `test_upload.txt` - 测试上传文件示例
- `download_me.txt` - 测试下载文件示例

## 特性

- 客户端可向服务端上传文件
- 客户端可从服务端下载文件
- 客户端可在服务端执行命令，并接收执行结果
- 服务端支持多客户端并发连接

## 系统要求

- 操作系统：Ubuntu 22.04
- 编译器：GCC (支持多线程编译)
- 依赖：POSIX 线程库 (pthread)

## 编译

在项目根目录运行：

```bash
gcc -pthread mtt_server.c -o mtt_server
gcc mtt_client.c -o mtt_client
```

## 运行

1. 先启动服务端：

```bash
./mtt_server
```

2. 在另一个终端启动客户端：

```bash
./mtt_client
```

3. 在客户端输入命令：

- `upload <filename>`：上传本地文件到服务端
- `download <filename>`：从服务端下载文件到当前目录
- `exec <command>`：在服务端执行命令并返回输出
- `quit`：退出客户端

## 示例

上传文件：

```bash
upload test_upload.txt
```

下载文件：

```bash
download download_me.txt
```

执行命令：

```bash
exec ls -la
```

## 注意

- 服务端监听 `127.0.0.1:8888`
- 文件传输和命令执行协议为简易文本协议，仅适用于信任网络环境
- 生产环境请勿直接使用此代码进行敏感操作
