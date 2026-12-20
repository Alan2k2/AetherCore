#pragma once

#include <aether/auth/auth.hpp>
#include <aether/core/config.hpp>
#include <aether/logging/logger.hpp>

#include <mutex>
#include <set>
#include <string>
#include <vector>

namespace aether::storage {

struct FileMetadata {
    std::string id;
    std::string organizationId;
    std::string ownerId;
    std::string originalName;
    std::string storageKey;
    std::string mimeType;
    size_t fileSize = 0;
    std::string checksum;
    std::string createdAt;
};

class ObjectStorageService {
public:
    FileMetadata registerUpload(const std::string& orgId,
                                const std::string& ownerId,
                                const std::string& originalName,
                                const std::string& mimeType,
                                const std::string& content) {
        static const std::set<std::string> allowedMimes = {
            "text/plain", "text/markdown", "application/json", "application/pdf", "image/png", "image/jpeg"
        };
        if (!allowedMimes.count(mimeType)) {
            throw core::ValidationException("Unsupported file MIME type: " + mimeType);
        }
        if (content.size() > 10 * 1024 * 1024) {
            throw core::ValidationException("File exceeds maximum allowed size (10MB)");
        }

        std::lock_guard<std::mutex> lock(mutex_);
        FileMetadata meta;
        meta.id = "file_" + std::to_string(files_.size() + 1);
        meta.organizationId = orgId;
        meta.ownerId = ownerId;
        meta.originalName = originalName;
        meta.storageKey = orgId + "/" + meta.id + "/" + originalName;
        meta.mimeType = mimeType;
        meta.fileSize = content.size();
        meta.checksum = auth::CryptoUtil::fnv1aHex(content);
        meta.createdAt = logging::isoTimestamp();
        files_.push_back(meta);
        return meta;
    }

    std::vector<FileMetadata> listForOrg(const std::string& orgId) const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<FileMetadata> out;
        for (const auto& f : files_) {
            if (f.organizationId == orgId) out.push_back(f);
        }
        return out;
    }

private:
    mutable std::mutex mutex_;
    std::vector<FileMetadata> files_;
};

} // namespace aether::storage
