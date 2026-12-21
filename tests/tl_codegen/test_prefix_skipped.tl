// Regression fixture: test.* declarations without an explicit #id must be skipped.
// These exist in the official Telegram schema (test.useConfigSimple, test.parseInputAppEvent)
// and have no stable constructor id — they are intentionally excluded from codegen.
//
// Expected: generator does not throw; no test_useConfigSimple struct in output.

---functions---

// No explicit #id — must be silently skipped.
test.useConfigSimple = help.ConfigSimple;
