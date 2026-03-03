#include "nyfs/backend/cache.h"

namespace nyfs {

CachingBackend::CachingBackend(std::unique_ptr<Backend> inner, size_t max_entries,
                               std::chrono::seconds ttl)
    : inner_(std::move(inner)), max_entries_(max_entries), ttl_(ttl) {}

std::optional<Inode> CachingBackend::cache_get(const std::string& key) {
    std::lock_guard lock(mutex_);
    auto it = map_.find(key);
    if (it == map_.end()) {
        ++misses_;
        return std::nullopt;
    }
    auto age = std::chrono::steady_clock::now() - it->second->ts;
    if (age > ttl_) {
        lru_.erase(it->second);
        map_.erase(it);
        ++misses_;
        return std::nullopt;
    }
    lru_.splice(lru_.begin(), lru_, it->second);
    ++hits_;
    return it->second->inode;
}

void CachingBackend::cache_put(const std::string& key, const Inode& inode) {
    std::lock_guard lock(mutex_);
    auto it = map_.find(key);
    if (it != map_.end()) {
        it->second->inode = inode;
        it->second->ts = std::chrono::steady_clock::now();
        lru_.splice(lru_.begin(), lru_, it->second);
        return;
    }
    if (map_.size() >= max_entries_) {
        auto& victim = lru_.back();
        map_.erase(victim.key);
        lru_.pop_back();
    }
    lru_.push_front({key, inode, std::chrono::steady_clock::now()});
    map_[key] = lru_.begin();
}

void CachingBackend::cache_evict(const std::string& key) {
    std::lock_guard lock(mutex_);
    auto it = map_.find(key);
    if (it != map_.end()) {
        lru_.erase(it->second);
        map_.erase(it);
    }
}

CachingBackend::Stats CachingBackend::stats() const {
    std::lock_guard lock(mutex_);
    return {hits_.load(), misses_.load(), map_.size(), max_entries_};
}

void CachingBackend::flush() {
    std::lock_guard lock(mutex_);
    lru_.clear();
    map_.clear();
}

std::optional<Inode> CachingBackend::lookup(const std::string& path) {
    if (auto cached = cache_get(path))
        return cached;
    auto result = inner_->lookup(path);
    if (result)
        cache_put(path, *result);
    return result;
}

std::vector<std::string> CachingBackend::list(const std::string& path) {
    return inner_->list(path);
}

int CachingBackend::read(const std::string& path, char* buf, size_t size, off_t offset) {
    return inner_->read(path, buf, size, offset);
}

int CachingBackend::create(const std::string& path, mode_t mode) {
    int rc = inner_->create(path, mode);
    if (rc == 0) cache_evict(path);
    return rc;
}

int CachingBackend::write(const std::string& path, const char* buf, size_t size, off_t offset) {
    int rc = inner_->write(path, buf, size, offset);
    if (rc >= 0) cache_evict(path);
    return rc;
}

int CachingBackend::truncate(const std::string& path, off_t size) {
    int rc = inner_->truncate(path, size);
    if (rc == 0) cache_evict(path);
    return rc;
}

int CachingBackend::mkdir(const std::string& path, mode_t mode) {
    return inner_->mkdir(path, mode);
}

int CachingBackend::unlink(const std::string& path) {
    int rc = inner_->unlink(path);
    if (rc == 0) cache_evict(path);
    return rc;
}

int CachingBackend::rmdir(const std::string& path) {
    int rc = inner_->rmdir(path);
    if (rc == 0) cache_evict(path);
    return rc;
}

int CachingBackend::rename(const std::string& from, const std::string& to, unsigned int flags) {
    int rc = inner_->rename(from, to, flags);
    if (rc == 0) {
        cache_evict(from);
        cache_evict(to);
    }
    return rc;
}

int CachingBackend::chmod(const std::string& path, mode_t mode) {
    int rc = inner_->chmod(path, mode);
    if (rc == 0) cache_evict(path);
    return rc;
}

int CachingBackend::utimens(const std::string& path, const struct timespec tv[2]) {
    int rc = inner_->utimens(path, tv);
    if (rc == 0) cache_evict(path);
    return rc;
}

int CachingBackend::symlink(const std::string& target, const std::string& linkpath) {
    return inner_->symlink(target, linkpath);
}

int CachingBackend::readlink(const std::string& path, char* buf, size_t size) {
    return inner_->readlink(path, buf, size);
}

int CachingBackend::link(const std::string& oldpath, const std::string& newpath) {
    int rc = inner_->link(oldpath, newpath);
    if (rc == 0) cache_evict(oldpath);
    return rc;
}

int CachingBackend::setxattr(const std::string& path, const std::string& name,
                             const char* value, size_t size, int flags) {
    int rc = inner_->setxattr(path, name, value, size, flags);
    if (rc == 0) cache_evict(path);
    return rc;
}

int CachingBackend::getxattr(const std::string& path, const std::string& name,
                             char* value, size_t size) {
    return inner_->getxattr(path, name, value, size);
}

int CachingBackend::listxattr(const std::string& path, char* list, size_t size) {
    return inner_->listxattr(path, list, size);
}

int CachingBackend::removexattr(const std::string& path, const std::string& name) {
    int rc = inner_->removexattr(path, name);
    if (rc == 0) cache_evict(path);
    return rc;
}

} // namespace nyfs
