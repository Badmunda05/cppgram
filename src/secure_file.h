#pragma once

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <cstddef>
#include <cstring>
#include <stdexcept>
#include <string>

namespace cppgram::detail {

// Opens `path` for the library's private files (session, temp session and SQLite store). The final path component is
// never followed: a symlink there fails with ELOOP and the call throws. The opened descriptor must refer to a regular
// file with exactly one hard link, and its mode is set to 0600 with fchmod. Every later step works on this descriptor,
// so no path is resolved a second time after the checks. Throws std::runtime_error on any refusal.
inline int open_private_file(const std::string& path, int flags, const char* what) {
    const int fd = ::open(path.c_str(), flags | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (fd < 0) {
        const int err = errno;
        if (err == ELOOP) {
            throw std::runtime_error(std::string(what) + " is a symlink; refusing to follow it: " + path);
        }
        throw std::runtime_error(std::string("cannot open ") + what + ": " + path + ": " + std::strerror(err));
    }
    struct stat st{};
    if (::fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_nlink != 1) {
        ::close(fd);
        throw std::runtime_error(std::string(what) + " must be a regular file with one hard link: " + path);
    }
    if ((st.st_mode & 07777) != 0600 && ::fchmod(fd, 0600) != 0) {
        const int err = errno;
        ::close(fd);
        throw std::runtime_error(std::string("cannot set private mode on ") + what + ": " + path + ": " +
                                 std::strerror(err));
    }
    return fd;
}

// Creates `path` with mode 0600 if it is missing, and tightens an existing regular file to 0600. A symlink is refused,
// and its target is never opened or chmod'ed.
inline void ensure_private_file(const std::string& path) {
    ::close(open_private_file(path, O_RDWR | O_CREAT, "session store"));
}

// Refuses a path that is itself a symlink. Used where the path is replaced by rename() rather than opened, so the
// link is never written through. Callers still treat this as a policy check, not as the only protection.
inline void refuse_symlink(const std::string& path) {
    struct stat st{};
    if (::lstat(path.c_str(), &st) == 0 && S_ISLNK(st.st_mode)) {
        throw std::runtime_error("refusing to use a symlink: " + path);
    }
}

// Writes the whole buffer to `fd`, retrying on EINTR. Returns false on any other error or a zero-length write.
inline bool write_all(int fd, const void* data, std::size_t size) {
    const auto* p = static_cast<const unsigned char*>(data);
    while (size > 0) {
        const ssize_t n = ::write(fd, p, size);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return false;
        p += n;
        size -= static_cast<std::size_t>(n);
    }
    return true;
}

// Reads a whole private file through an O_NOFOLLOW descriptor. Returns false when the file does not exist. Throws when
// the path is a symlink or is not a regular file.
inline bool read_private_file(const std::string& path, std::string& out) {
    const int fd = ::open(path.c_str(), O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0) {
        const int err = errno;
        if (err == ENOENT) return false;
        if (err == ELOOP) throw std::runtime_error("refusing to follow a symlink: " + path);
        throw std::runtime_error("cannot read " + path + ": " + std::strerror(err));
    }
    struct stat st{};
    if (::fstat(fd, &st) != 0 || !S_ISREG(st.st_mode)) {
        ::close(fd);
        throw std::runtime_error("not a regular file: " + path);
    }
    out.clear();
    char buf[4096];
    for (;;) {
        const ssize_t n = ::read(fd, buf, sizeof buf);
        if (n < 0 && errno == EINTR) continue;
        if (n < 0) {
            const int err = errno;
            ::close(fd);
            throw std::runtime_error("cannot read " + path + ": " + std::strerror(err));
        }
        if (n == 0) break;
        out.append(buf, static_cast<std::size_t>(n));
    }
    ::close(fd);
    return true;
}

// Descriptor-based writer for the download partial and its sidecar. open() goes through open_private_file, so a
// symlink or a file with more than one hard link is refused before anything is truncated or written. The file
// offset is kept at the end, so writes append.
class PrivateWriter {
public:
    PrivateWriter() = default;
    PrivateWriter(const PrivateWriter&) = delete;
    PrivateWriter& operator=(const PrivateWriter&) = delete;
    ~PrivateWriter() { close(); }

    // Opens or creates `path`. Throws std::runtime_error when the path is refused.
    void open(const std::string& path, const char* what) {
        close();
        fd_ = open_private_file(path, O_WRONLY | O_CREAT, what);
        failed_ = false;
        if (::lseek(fd_, 0, SEEK_END) < 0) {
            const int err = errno;
            close();
            throw std::runtime_error(std::string("cannot seek in ") + what + ": " + path + ": " + std::strerror(err));
        }
    }
    bool is_open() const { return fd_ >= 0; }
    // Current file size in bytes, or -1 when nothing is open.
    std::int64_t size() const {
        struct stat st{};
        if (fd_ < 0 || ::fstat(fd_, &st) != 0) return -1;
        return static_cast<std::int64_t>(st.st_size);
    }
    // Cuts the file to `length` bytes and moves the offset to the new end.
    bool truncate(std::int64_t length) {
        if (fd_ < 0 || failed_) return false;
        if (::ftruncate(fd_, static_cast<off_t>(length)) != 0 || ::lseek(fd_, 0, SEEK_END) < 0) failed_ = true;
        return !failed_;
    }
    bool write(const void* data, std::size_t size) {
        if (fd_ < 0 || failed_) return false;
        if (!write_all(fd_, data, size)) failed_ = true;
        return !failed_;
    }
    // Closes the descriptor. Returns false if any earlier write or the close itself failed.
    bool close() {
        if (fd_ >= 0) {
            if (::close(fd_) != 0) failed_ = true;
            fd_ = -1;
        }
        return !failed_;
    }

private:
    int fd_ = -1;
    bool failed_ = false;
};

}  // namespace cppgram::detail
