# CppGram with NTgCalls 2.1.0

Linux and WSL audio example for a single active group call. The SDK has no runtime dependency on NTgCalls. Set `NTG_DIR` to a trusted NTgCalls 2.1.0 shared distribution containing `include/ntgcalls.h` and `lib/libntgcalls.so` for your architecture. The helper defaults to the copy under `~/ShizuMusic-master/vendor/ntgcalls`. Run from the repository root.

## Check without a Telegram account

```bash
JOBS=1 bash examples/live_tests/ntgcalls/check.sh
```

The helper enables the optional targets in the existing build/phase9 cache. It runs an adapter test with simulated callbacks, then creates an NTgCalls call object and attaches temporary silent PCM through the real shared library. Neither step checks remote audio. Use a separate BUILD_DIR if desired. Configure with `-DCPPGRAM_NTGCALLS_EXAMPLE=OFF` to remove both targets from a reused cache.

## Join an active call

Use your own test group with a public username and a signed-in user account that is already a member and can speak. Use a private, owner-only CppGram session file in a protected directory. Stop other clients using that file. The example does not sign in or join groups. It sends audio unmuted. Use your own short voice recording and obtain permission from participants.

```bash
ffmpeg -nostdin -i my-voice.wav -vn -ac 2 -ar 96000 -f s16le my-voice.pcm
read -rp 'API ID: ' TG_API_ID
read -rsp 'API hash: ' TG_API_HASH && echo
read -rp 'Existing session file (absolute path): ' TG_SESSION
export TG_API_ID TG_API_HASH TG_SESSION
build/phase9/examples/live_tests/ntgcalls/cppgram_ntgcalls --live group_username my-voice.pcm
unset TG_API_ID TG_API_HASH TG_SESSION
```

Replace group_username with your test group's username. The PCM input must be headerless signed 16-bit little-endian stereo at 96 kHz. NTgCalls reads the local file directly. The example leaves at end of stream, on Ctrl+C or on playback error. If the process is killed, check the call manually. Verify sound with a second participant. A connected transport alone cannot establish that others heard audio.
