# Multiple MTProto accounts

Include `<cppgram/account_manager.hpp>` and link the existing full `cppgram::cppgram` target.
The manager is header-only. It starts no worker, event loop or socket when you register an account.
Use one manager on a single owner thread. Each initialized account has its own Client.

## Switching between two previously authorized accounts

```cpp
#include <cppgram/account_manager.hpp>

void example(cppgram::ClientOptions first, cppgram::ClientOptions second) {
    // Set separate private session paths or backends in the calling application.
    cppgram::AccountManager accounts;
    accounts.add("work", std::move(first));
    accounts.add("personal", std::move(second));

    auto& work = accounts.select("work");
    if (!work.probe_session()) throw std::runtime_error("Work login required");

    // Connect without changing the selection. Check authorization before switching.
    auto& personal = accounts.connect("personal");
    if (!personal.probe_session()) throw std::runtime_error("Personal login required");
    accounts.select("personal");
    auto me = accounts.active().get_me();
    (void)me;

    accounts.unload("work");
    accounts.disconnect_all();
}
```

Use separate existing session files in a private directory, for example `work.session` and
`personal.session`. Both options default to the same path, so set them explicitly. For ephemeral
accounts give each its own `std::make_shared<cppgram::MemorySessionBackend>()`.
Two distinct custom backends must not wrap the same storage. The manager rejects duplicate names,
repeated nonempty session strings, shared backend objects and matching known file paths at registration.
It cannot identify aliases created later, storage inside arbitrary custom backends, or other processes
using the same file. Do not change session paths or symlinks while registered.

## Lifecycle

- `client(name)` creates the client on first use without connecting. Install handlers here.
- `connect(name)` opens a transport if necessary. Login or restored session authorization is separate.
- `select(name)` connects if needed, then selects the client. A thrown connect leaves the previous selection intact.
  Other accounts stay online. `active()` throws if nothing is selected.
- `status(name)` and `list()` take local snapshots without opening clients. Check `connected` independently of
  `active`. The optional `auth` field is empty until a client is initialized. No background polling occurs.
- `disconnect(name)` closes the transport and clears its selection, keeping the client and handlers.
  `disconnect_all()` tries every account before rethrowing the first error.
- `unload(name)` also frees the client and handlers. The registered options and backend remain.
  `remove(name)` drops the registration and returns false for unknown names. Neither operation logs out
  of Telegram or deletes a session file. The last owner of a memory backend releases its in-memory data.
- Client references expire on unload, removal or manager destruction. Finish asynchronous work and stop
  update loops before these operations. Never alter the registry inside client callbacks.

## Local tests

From a configured full build with GoogleTest and ENABLE_TESTS enabled, run

```bash
cmake --build build/phase9 -j1 --target cppgram_features_test
./build/phase9/tests/cppgram_features_test --gtest_filter='AccountManager.*'
```

Tests use local loopback servers and memory backends. They do not sign into Telegram.
