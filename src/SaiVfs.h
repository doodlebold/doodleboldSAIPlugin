#pragma once

// The file system inside a SAI v1 file, as libsai's README describes it: 4096-byte pages, every 512th a table of the checksums
// and next-page links of the pages after it, the root folder's entries on page 2, and each file a chain of pages.
#include "SaiCipher.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace sai_plugin {

static_assert(std::endian::native == std::endian::little, "SAI files are little-endian and libsai reads them as they lie");


// Page 1 holds the file system's header ("VFS-0001"), page 2 the root folder's entries.
inline constexpr std::uint32_t kHeaderPage = 1;
inline constexpr std::uint32_t kRootFolderPage = 2;

// The fewest pages a SAI file has: the first table, the header and the root folder.
inline constexpr std::uint32_t kFewestPages = 3;

// A folder page holds this many entries (64 bytes each).
inline constexpr std::size_t kEntriesPerFolderPage = sizeof(Page::folder) / sizeof(FolderEntry);

// The decrypted pages of a SAI v1 file held in memory. Keeps one table and one data page decrypted at a time; nothing is
// shared between readers, so each read call has its own.
class PageReader {
public:
    // Throws NOT_THIS_FORMAT unless the bytes are whole pages and the first table's checksum is right.
    explicit PageReader(std::span<const std::uint8_t> file);

    std::uint32_t pageCount() const { return m_pageCount; }

    // Throws TRUNCATED when the header (page 1) counts more pages than the file has. SAI counts the table that would follow
    // a full span of pages before writing it (libsai's 512-page sample counts 513), so that one may be missing.
    void checkPageCount();

    // A data page, decrypted and checked; valid until the next call.
    const Page& dataPage(std::uint32_t index);

    // The page after `index` in its chain, 0 at the end.
    std::uint32_t nextPage(std::uint32_t index);

private:
    const Page& table(std::uint32_t pageIndex);

    std::span<const std::uint8_t> m_file;
    std::uint32_t m_pageCount = 0;
    Page m_table{};
    std::uint32_t m_tableIndex = ~0u;
    Page m_data{};
    std::uint32_t m_dataIndex = ~0u;
};

// Whether the first table page of a file (its first 4096 bytes) decrypts with a matching checksum.
bool firstTableChecks(std::span<const std::uint8_t> firstPage);

// One file inside, read front to back along its chain of pages.
class VfsFile {
public:
    VfsFile(PageReader& pages, const FolderEntry& entry);

    std::size_t size() const { return m_size; }
    std::size_t left() const { return m_size - m_at; }

    // Copies the next `size` bytes to `out`, or skips them when `out` is null. Throws CORRUPT past the end.
    void read(void* out, std::size_t size);
    void skip(std::size_t size) { read(nullptr, size); }

    template <typename T> T read() {
        T value;
        read(&value, sizeof value);
        return value;
    }

private:
    PageReader& m_pages;
    std::uint32_t m_page;
    std::size_t m_inPage = 0;
    std::size_t m_at = 0;
    std::size_t m_size;
    std::uint32_t m_pagesVisited = 1;
};

// A folder's entries, from its first page along its chain.
std::vector<FolderEntry> folderEntries(PageReader& pages, std::uint32_t firstPage);

std::optional<FolderEntry> findEntry(const std::vector<FolderEntry>& entries, std::string_view name);

std::string_view entryName(const FolderEntry& entry);

}
