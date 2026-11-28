# REPPO 文本摘要代理

这是早期日 / 周总结功能使用的独立示例。客户端向 `POST /v1/ai/summary` 发送文本，代理在服务器上调用 DeepSeek 并返回 `content`。当前设备的语音待办和灵感使用另一套转写与整理接口，接入方式见[固件说明](../../README.md)。

## 本地启动

在本目录执行以下命令，创建运行环境并复制配置模板。

```sh
python3 -m venv .venv
. .venv/bin/activate
python -m pip install -r requirements.txt
(umask 077 && cp -n .env.example .env)
```

将自己的模型 API 密钥填入 `.env` 的 `DEEPSEEK_API_KEY`，将 `DEVICE_TOKEN` 设为独立的随机设备令牌（例如使用 `openssl rand -hex 32` 生成）。模板中的两个凭据默认为空。可以通过 `DEEPSEEK_MODEL` 配置账户可用的模型。

```sh
python app.py
```

服务默认监听 `127.0.0.1:8080`。另开终端，在同一个目录验证。

```sh
curl -fsS http://127.0.0.1:8080/health
. ./.env
curl -fsS http://127.0.0.1:8080/v1/ai/summary \
  -H "Authorization: Bearer ${DEVICE_TOKEN}" \
  -H 'Content-Type: application/json' \
  -d '{"prompt":"用一句话概括本周的阅读任务。"}'
```

## 部署到 Linux 服务器

在采用 dnf 的服务器上，`bash install_on_ecs.sh` 会安装依赖，将服务复制到 `~/reppo-ai-proxy/`，并注册 systemd 单元。编辑该目录下的 `.env` 后，运行 `sudo systemctl restart reppo-ai-proxy`。

远程客户端通过 HTTPS 发送设备令牌。将 [Nginx 示例](nginx.example.conf) 中的 `api.example.com` 换成自己的域名，设置该域名的 DNS 和 TLS 证书，代理到回环地址的 8080 端口。配置 HTTPS 后可通过 `https://你的域名/health` 检查服务状态。
