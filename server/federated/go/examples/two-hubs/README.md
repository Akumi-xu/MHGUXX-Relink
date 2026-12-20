# 两个本机 hub 的联邦示例

这个例子在本机启动 A、B 两台 Go 联邦服务器（MHGF v3），用 TLS 控制端口互相加入联邦
（演示用 `-federation-allow '*'` 接受任意有效身份；正式部署请列出对方身份），
然后打印各自的游戏端口、控制端口、Web 端口和 well-known 地址。

```sh
./run.sh
```

脚本会：

1. 在 `server/federated/go/` 构建 `mhgu-hub-go`；
2. 在临时目录生成两份 Ed25519 身份；
3. 启动：
   - A：游戏 `127.0.0.1:39510`，控制 `127.0.0.1:39514`，Web `127.0.0.1:39511`
   - B：游戏 `127.0.0.1:39520`，控制 `127.0.0.1:39524`，Web `127.0.0.1:39521`
   两端各带 `-control-addr` 与 `-federation-allow '*'`，并用 `-federate http://<对方的 Web 地址>`
   从对方的 well-known 文档取得身份和控制端口；
4. 按 Ctrl-C 同时停止两台服务器。

A 先启动，所以它的第一次连接可能因为 B 还没启动而打印一行 `connection refused`；约 10 秒后会自动重试成功。

验证联邦是否生效：

```sh
curl -s http://127.0.0.1:39511/.well-known/mhgu-federation
curl -s http://127.0.0.1:39511/api/hubs
go run ../peer-probe -peer http://127.0.0.1:39511 -list
```

正式使用时，把各自的 `ed25519:` 身份写进对方的 `-federation-allow`，并把 `-federate` 的第二项
写成 `ed25519:<id>`（不再依赖 well-known 发现）；监听地址不要暴露在公网。协议细节见
[`../../../../../docs/FEDERATION.md`](../../../../../docs/FEDERATION.md)。

## Docker Compose

```sh
docker compose up --build
```

同样得到 A/B 两台联邦服务器。身份文件保存在命名卷里；`hub-a` / `hub-b` 两个服务名在
Compose 网络内可直接解析。
