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

## Check audio across six sources

Run `JOBS=1 bash examples/live_tests/ntgcalls/voice.sh` first. This runs a simulated
six-source sequence and prepares each local PCM input individually with the installed
library. It does not join Telegram. Python 3 generates temporary signals. No microphone
or music file is needed.

For the optional live check, use a separate signed-in CppGram user session you
control, with owner-only permissions. Stop any other client using that session.
Use an active, consenting test group as above, with a second participant listening.
Run `JOBS=1 bash examples/live_tests/ntgcalls/voice.sh --live`. Enter credentials
only in that local terminal. The assistant joins unmuted and switches sources five
times in one call. Each four-second input contains one to six short beeps in order.
The script leaves on completion and removes temporary PCM files. After a timeout
or interruption verify the assistant has left.

A transport PASS means six local end events and a successful leave. Only report
listener PASS if the second participant confirms all six groups. This diagnostic
does not reproduce ShizuMusic's decoder, queue or long-duration playback.

## Diagnose lookup before joining

Run `JOBS=1 bash examples/live_tests/ntgcalls/voice.sh --probe` with the same
signed-in user session. Enter the public group username, with or without @.
The probe makes Telegram requests but does not join a group, enter a call or
send audio. No new session is needed if assistant_session passes.

Check the group username and access if resolution fails. For membership UNKNOWN,
verify manually in Telegram. For no usable reference, confirm that the correct
group has a running voice chat and that the assistant can see it. A scheduled
call must be started. Exit 3 means the probe did not find a suitable call or
the account was reported absent. A successful lookup cannot prove speaking
rights or audibility. Run --live only in an authorized test call.
