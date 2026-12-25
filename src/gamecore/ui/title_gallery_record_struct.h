#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// titleGalleryRecords: 33 records, stride 20 (title_gallery's clear loop, 401c8a7c).
struct TitleGalleryRecord {
    std::uint16_t fileIndex;  // guess
    std::uint8_t pad02[0x2];
    std::int32_t moduleObj;    // guess
    std::int32_t loadBuffer;   // guess
    std::uint32_t loadStatus;  // guess
    std::int32_t alpha;        // guess
};

static_assert(offsetof(TitleGalleryRecord, fileIndex) == 0x00);
static_assert(offsetof(TitleGalleryRecord, moduleObj) == 0x04);
static_assert(offsetof(TitleGalleryRecord, loadBuffer) == 0x08);
static_assert(offsetof(TitleGalleryRecord, loadStatus) == 0x0C);
static_assert(offsetof(TitleGalleryRecord, alpha) == 0x10);
static_assert(sizeof(TitleGalleryRecord) == 0x14);

}  // namespace gamecore
