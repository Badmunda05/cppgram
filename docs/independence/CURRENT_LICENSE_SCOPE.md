# Distribution review for CppGram 2.0.0

## Source archive

The MIT grant in LICENSE applies to original CppGram contributions. Keep NOTICE, LICENSES and upstream copyright headers. The archive contains cpp-httplib and three legacy authorization definitions attributed to WTelegramClient. The respective MIT texts are included. [Earlier attribution](TDLIB_HISTORICAL_AUTH_SOURCE.md) remains part of the provenance record.

The base schema uses protocol declarations from Telegram's public reference. The [Telegram API terms](https://core.telegram.org/api/terms) describe conditions for client applications. Those terms do not establish an MIT grant for all third-party schemas. The Bot API generator and its history are described in [the provenance record](BOTAPI_FINAL_PROVENANCE.md).

## Generated files

The source ZIP excludes the two supplemental TL files, the generated api.h and all 20 api_impl translation units. The local generator reads grammers-tl-types 0.12.0 and Telethon v1.21. See the [exact sources and hashes](../../schema/README.md). The former package declares MIT or Apache-2.0 and the latter declares MIT. Package labels alone do not verify earlier authorship of each protocol declaration.

The Layer 233 comparison reproduced 320 exact matches, two historical aliases and two field adaptations. The compatibility checks included Telegram Android field behavior. The generated C++ matched outputs previously attributed in part to TDLib. Earlier source packages retain their original notices. Independent clearance of all 324 entries remains unresolved.

## Before redistributing a build

Review the actual generated code, installed headers and linked libraries. If the distribution includes covered TDLib source or derivatives, retain the applicable copyright notices and the [Boost Software License](https://www.boost.org/LICENSE_1_0.txt). The license has a limited exception for machine-executable object code. An SDK containing source headers needs its own review. Boost headers are also an external dependency for the Boost webhook option.

No blanket MIT-only clearance is claimed. The source packaging checks establish file contents and reproducibility. They cannot decide copyright ownership.
