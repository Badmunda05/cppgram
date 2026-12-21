# Phase 6 HTTP backend provenance

- Upstream: https://github.com/yhirose/cpp-httplib
- Release tag: v0.72.0, observed 2026-12-18 through GitHub release API.
- Header: https://raw.githubusercontent.com/yhirose/cpp-httplib/v0.72.0/httplib.h
- License: https://raw.githubusercontent.com/yhirose/cpp-httplib/v0.72.0/LICENSE
- Header SHA256: f80415b523826eba32ce12cbcea998e90b0af70074216335baa1b61c677e5ed6
- License SHA256: 4b45cbe16d7b71b89ae6127e26e0d90a029198ca5e958ad8e3d0b8bbed364d8b
- Upstream header and license retained byte-for-byte. The adapter is original
  CppGram code; no old Boost/Beast implementation is copied into its body.
- This component is unrelated to the unresolved TDLib Layer 233 declarations.
- TLS terminates at a separately managed reverse proxy; no optional cpp-httplib
  TLS/compression backend is enabled by this source target.
