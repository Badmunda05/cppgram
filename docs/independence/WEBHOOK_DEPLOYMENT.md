# Webhook deployment (cppgram::botapi105_webhook)

Status: written, NOT deployed, NOT tested in this environment. Every item below is a requirement, and each needs
validation on the owner's infrastructure before use.

## 1. What the listener is

`cppgram::WebhookServer` is a plain HTTP/1.1 listener built on Boost.Asio and Boost.Beast. It:

- accepts only POST on the configured path (query strings are ignored for matching);
- checks the header `X-Telegram-Bot-Api-Secret-Token` with a constant-time comparison (WebhookHandler);
- limits the request body (`max_body_bytes`, default 1 MiB) and answers 413 above it;
- limits the time to read a request (`read_timeout`) and to write the answer (`write_timeout`);
- limits concurrent connections (`max_concurrent_connections`); extra connections are closed at once;
- runs `worker_threads` threads, which also run the handlers;
- on `stop()`, stops accepting, waits up to `shutdown_grace` for requests in progress, then closes the rest and joins.

It does **not** speak TLS. Telegram requires an HTTPS webhook URL, so TLS must be terminated by a reverse proxy.

## 2. Required deployment shape

    Telegram  --HTTPS (TLS 1.2+)-->  reverse proxy  --HTTP, loopback only-->  WebhookServer (bind 127.0.0.1)

- Bind the listener to 127.0.0.1 (the default) or to a private interface. Never bind it to 0.0.0.0 without a firewall.
- The proxy must enforce a body limit at least as small as `max_body_bytes` (Telegram updates are small), and a
  request timeout. The listener's own limits are a second layer, not a replacement.
- The proxy must forward only the webhook path. Deny everything else.
- Use a certificate from a public CA, with a complete chain. Telegram rejects self-signed certificates unless the
  owner uploads the certificate with setWebhook.

## 3. Secret token

- Generate at least 32 random characters from `A-Za-z0-9_-` (the Telegram rule allows 1 to 256).
- Pass it to `setWebhook` as `secret_token` and to `WebhookServerOptions::secret_token`. Store it in the environment or a
  secret store. Never commit it, and never write it to a log.
- Rotate it by calling setWebhook with the new token, then restarting the listener with the same value.

## 4. Timeouts and limits (defaults and guidance)

| Option | Default | Guidance |
|---|---|---|
| read_timeout | 10 s | keep short; a slow client should not hold a worker |
| write_timeout | 10 s | keep short |
| max_body_bytes | 1 MiB | Telegram updates are far smaller; lower it if the proxy allows |
| max_concurrent_connections | 64 | size to the worker count and handler latency |
| worker_threads | 2 | handlers run on these threads; a slow handler blocks one thread |
| shutdown_grace | 10 s | longer than the slowest handler you expect |

Handlers run on the listener's worker threads. A handler that calls the Telegram API can take up to the client's
request timeout (70 s by default). Keep handlers short, or hand work to your own queue.

## 5. Operating the process

- Run the listener under a supervisor that restarts it on failure, with the environment variables set there.
- Send SIGINT or SIGTERM and let `stop()` drain. The shutdown grace period bounds the exit time.
- Log the listener's messages. They never include the secret token or the request body.
- Monitor 401 and 413 responses. A rise in 401 means a wrong secret or a scan. A rise in 413 means a large body.

## 6. Known limits (to validate)

- No HTTP keep-alive: each connection carries one request, then closes.
- No HTTP/2.
- A request that arrives in several TCP segments is read until complete or until read_timeout.
- Only the listed options exist. There is no IP allow-list. Use the firewall or the proxy for that.
- Not validated against a live Telegram webhook. Owner validation is required (V-WEBHOOK-1 in VALIDATION_PENDING.md).
