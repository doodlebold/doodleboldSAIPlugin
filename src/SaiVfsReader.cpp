#include "SaiError.h"
#include "SaiVfs.h"

#include <cstring>

namespace sai_plugin {

namespace {

[[noreturn]] void corrupt(const char* what) {
    fail(DOODLEBOLD_ERROR_CORRUPT, what);
}

Page decryptTable(const std::uint8_t* bytes, std::uint32_t pageIndex) {
    Page page;
    std::memcpy(page.u8.data(), bytes, kPageSize);
    decryptTable(page, pageIndex);
    return page;
}

bool checksumMatches(const Page& table) {
    return table.entries[0].checksum == tableChecksum(table);
}

}

bool firstTableChecks(std::span<const std::uint8_t> firstPage) {
    return firstPage.size() >= kPageSize && checksumMatches(decryptTable(firstPage.data(), 0));
}

PageReader::PageReader(std::span<const std::uint8_t> file) : m_file(file) {
    if (file.size() % kPageSize != 0 || file.size() / kPageSize < kFewestPages || file.size() / kPageSize > UINT32_MAX ||
        !firstTableChecks(file))
        fail(DOODLEBOLD_ERROR_NOT_THIS_FORMAT, "");
    m_pageCount = static_cast<std::uint32_t>(file.size() / kPageSize);
}

void PageReader::checkPageCount() {
    // The header: 8 unknown bytes, "VFS-0001", then the page count.
    constexpr std::size_t kPageCountAt = 16;
    std::uint32_t counted = 0;
    std::memcpy(&counted, dataPage(kHeaderPage).u8.data() + kPageCountAt, sizeof counted);
    const bool onlyTheNextTableMissing = counted == m_pageCount + 1 && m_pageCount % kTableSpan == 0;
    if (counted > m_pageCount && !onlyTheNextTableMissing)
        fail(DOODLEBOLD_ERROR_TRUNCATED, "the file ends too soon");
}

const Page& PageReader::table(std::uint32_t pageIndex) {
    const auto tableIndex = tableOf(pageIndex);
    if (tableIndex != m_tableIndex) {
        m_table = decryptTable(m_file.data() + std::size_t{tableIndex} * kPageSize, tableIndex);
        if (!checksumMatches(m_table))
            corrupt("a page table's checksum is wrong");
        m_tableIndex = tableIndex;
    }
    return m_table;
}

const Page& PageReader::dataPage(std::uint32_t index) {
    if (index == m_dataIndex)
        return m_data;
    if (index >= m_pageCount || isTablePage(index))
        corrupt("a page link points outside the file");
    const std::uint32_t checksum = table(index).entries[index % kTableSpan].checksum;
    if (checksum == 0)
        corrupt("a page link points to an unused page");
    std::memcpy(m_data.u8.data(), m_file.data() + std::size_t{index} * kPageSize, kPageSize);
    decryptData(m_data, checksum);
    m_dataIndex = ~0u;
    if (pageChecksum(m_data) != checksum)
        corrupt("a page's checksum is wrong");
    m_dataIndex = index;
    return m_data;
}

std::uint32_t PageReader::nextPage(std::uint32_t index) {
    if (index >= m_pageCount)
        corrupt("a page link points outside the file");
    return table(index).entries[index % kTableSpan].nextPage;
}

VfsFile::VfsFile(PageReader& pages, const FolderEntry& entry) : m_pages(pages), m_page(entry.firstPage), m_size(entry.size) {}

void VfsFile::read(void* out, std::size_t size) {
    if (size > left())
        corrupt("a part of the file ends too soon");
    auto* to = static_cast<std::uint8_t*>(out);
    while (size > 0) {
        if (m_inPage == kPageSize) {
            m_page = m_pages.nextPage(m_page);
            m_inPage = 0;
            // A chain longer than the file has pages loops.
            if (m_page == 0 || ++m_pagesVisited > m_pages.pageCount())
                corrupt("a part of the file ends too soon");
        }
        const std::size_t piece = std::min(size, kPageSize - m_inPage);
        if (to) {
            std::memcpy(to, m_pages.dataPage(m_page).u8.data() + m_inPage, piece);
            to += piece;
        }
        m_inPage += piece;
        m_at += piece;
        size -= piece;
    }
}

std::vector<FolderEntry> folderEntries(PageReader& pages, std::uint32_t firstPage) {
    std::vector<FolderEntry> entries;
    std::uint32_t visited = 0;
    for (std::uint32_t page = firstPage; page != 0; page = pages.nextPage(page)) {
        if (++visited > pages.pageCount())
            corrupt("a folder's pages loop");
        const Page& data = pages.dataPage(page);
        for (const FolderEntry& entry : data.folder) {
            if (entry.flags == 0)
                return entries;
            entries.push_back(entry);
        }
    }
    return entries;
}

std::string_view entryName(const FolderEntry& entry) {
    return {entry.name, strnlen(entry.name, sizeof entry.name)};
}

std::optional<FolderEntry> findEntry(const std::vector<FolderEntry>& entries, std::string_view name) {
    for (const FolderEntry& entry : entries)
        if (entryName(entry) == name)
            return entry;
    return std::nullopt;
}

}
