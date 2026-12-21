# Streaming Media Download

**Branch:** `advanced-client-api`

---

## Overview

`StreamDownload` provides a lazy, C++20 input-iterator-based streaming download for
Telegram media. Bytes are fetched from the MTProto `upload.getFile` family of functions
in configurable chunks, without loading the entire file into memory.

---

## `FileRef` — Type-Safe File Identifier

```cpp
#include <cppgram/stream.hpp>

struct FileRef {
    int32_t     dc_id;
    int64_t     id;
    int64_t     access_hash;
    std::string file_reference;  // bytes, as std::string
    int64_t     file_size;
    std::string mime_type;
    int64_t     volume_id;       // for location-based files

    bool valid() const noexcept { return id != 0 && dc_id != 0; }
};
```

---

## Extracting a `FileRef` from a Message

```cpp
auto ref = client.file_ref_from(message);
if (!ref.valid()) {
    std::cerr << "Message has no downloadable media\n";
    return;
}
```

The extractor reads `message.media` and maps `MediaInfo` fields:

| `MediaInfo` field | `FileRef` field |
|-------------------|-----------------|
| `media.id`        | `id`            |
| `media.access_hash` | `access_hash` |
| `media.size`      | `file_size`     |
| `media.mime_type` | `mime_type`     |
| `media.dc_id`     | `dc_id`         |
| `media.file_reference` | `file_reference` (bytes → string) |

---

## Download to File

```cpp
// Simplest: download everything into a local file
client.download_to_file(ref, "/tmp/photo.jpg");
```

---

## Streaming Iterator

```cpp
// Lazy streaming: one network round-trip per chunk
auto stream = client.stream_download(ref);
for (const std::vector<uint8_t>& chunk : stream) {
    out.write(reinterpret_cast<const char*>(chunk.data()), chunk.size());
}
```

---

## Read All at Once

```cpp
// Collect all chunks into one buffer
std::vector<uint8_t> data = client.stream_download(ref).read_all();
```

---

## `StreamDownload` API

```cpp
class StreamDownload {
public:
    struct DownloadChunk {
        std::vector<uint8_t> bytes;
        bool                 is_last;
        std::size_t          size() const { return bytes.size(); }
        const uint8_t*       data() const { return bytes.data(); }
    };

    using Fetcher = std::function<DownloadChunk(int64_t offset)>;

    explicit StreamDownload(Fetcher fetcher, int64_t total_size,
                            int32_t chunk_size = 512 * 1024);

    struct Iterator { /* C++20 input iterator over DownloadChunk */ };
    Iterator              begin();
    std::default_sentinel_t end();

    std::vector<uint8_t>  read_all();
};
```

---

## Custom Fetcher

```cpp
// Use a custom fetcher for any byte-range source
auto stream = cppgram::StreamDownload(
    [&](int64_t offset) -> cppgram::StreamDownload::DownloadChunk {
        auto bytes = my_http_range_request(url, offset, chunk_size);
        bool is_last = (offset + bytes.size() >= total_size);
        return { std::move(bytes), is_last };
    },
    /*total_size=*/file_size,
    /*chunk_size=*/1024 * 1024
);
```

---

## Performance Notes

- Default chunk size: **512 KiB** — matches Telegram's recommended upload chunk.
- For DC-local files, throughput is typically 2–10 MB/s per connection.
- `download_to_file` buffers one chunk in memory at a time.
- `read_all()` pre-allocates `total_size` bytes to avoid reallocations.
- File reference bytes expire; re-fetch `FileRef` if you get `FILE_REFERENCE_EXPIRED`.
