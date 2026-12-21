# Historical TDLib authentication source (superseded 2026-12-16)

**Superseded.** These three declarations no longer live in schema/layer233_extra.tl and no longer cite TDLib as
their source. They are now in schema/mtproto_legacy_auth.tl, sourced from wiz0u/WTelegramClient (MIT Licence)
instead — see that file's header and docs/independence/CURRENT_LICENSE_SCOPE.md, "2026-12-16 investigation". This
record is kept for history: it is still an accurate account of where these three came from before that change,
and TDLib's BSL-1.0 licence terms (notice preservation) still apply to any copy of CppGram made before this
change, or to anyone who already received the declarations under the TDLib sourcing described below.


Upstream: https://github.com/tdlib/td/tree/v1.0.0

Source: td/generate/scheme/mtproto_api.tl

License: Boost Software License 1.0

Source SHA256:
fffef8eba681ee804c242c697f45c860465faf55c27763c9f507d3ce82612b8f

These declarations are in schema/layer233_extra.tl.

Imported declarations:
- p_q_inner_data#83c95aec
- p_q_inner_data_temp#3c6a84d4
- server_DH_params_fail#79cb045d

Adaptation:
The pq, p and q fields use bytes instead of string,
preserving the existing CppGram binary representation.

All three adapted declarations match the existing
CppGram declarations exactly.

Historical license text matches LICENSES/BSL-1.0.txt.

Evidence report SHA256:
c043262e6b12a1f095644303971de50c35d4df071a535a4de6aa050a839bf80a

This establishes an alternative source for these
three declarations. It does not establish complete
release-wide copyright clearance.
