# CppGram 2.0.0 • Live release checks

Run this on the Linux or WSL computer with the build dependencies installed.
The launcher uses build/phase9 by default and reuses the CMake cache.
Use an otherwise idle test bot and a private chat you control. The test
opens fresh bot sessions. The reconnect test briefly interrupts only
its local relay connection. No flood test is scheduled.

```bash
JOBS=2 bash tools/validate_live.sh
```

The launcher first builds the runner and checks the no-credential paths.
For just that step run it with --offline. The initial source preparation
still needs the schema cache or a network connection. Enter the API ID,
API hash and bot token only at the local hidden prompts. No phone login
or OTP is needed. Do not publish a terminal transcript containing secrets.

1. The session test checks encryption, wrong-passphrase rejection, saved
   key reuse and the same bot identity after reopening the session.
2. The reconnect test routes login migrations through per-DC loopback relays. It drops the authenticated connection, checks for a new TCP connection and restored authorization, then verifies the same bot via
   get_me. It can take over 90 seconds. The launcher stops on failure.
3. The runner prints a fresh /cppgram_ command and the authenticated bot's
   username. Send that command only in your private chat with that bot
   within three minutes. The bot sends a tagged message, edits it, checks
   the returned text through a separate read, sends a 4096-byte document,
   downloads it and compares every byte. It deletes its two test messages
   and checks that both are gone. Your command is left intact.

The private test is excluded from the runner's all option. It ignores
groups, outgoing messages and mismatched codes. If the network fails or the
process is interrupted, check the chat for leftover messages. The launcher
uses a temporary local directory and an ephemeral passphrase. Local cleanup
does not revoke server-side authorizations.

Only LIVE VALIDATION PASS means all three checks succeeded on your machine.
If a check fails, share only its stage or a redacted RESULT line. No bot token,
session file, API hash or challenge is needed for troubleshooting.

## Release scope

The source kit excludes the two additional TL inputs and 21 generated C++
files. Keep those outputs out of the release archive. The source kit and a
built checkout differ in licensing scope. Review schema/README.md and NOTICE.
The ownership history of imported Layer 233 declarations remains incomplete.
Boost headers are still a separately licensed external dependency for some
configurations. This update makes no MIT-only clearance claim.
