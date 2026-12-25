#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// A `_PartitionConf` record (csv partition_conf, 0xC): one row of the sheet managerPartitionConf holds.
// initmanagerPartitionConf creates partition from size; getPartitionByName matches name.
struct PartitionConf {
    std::uint32_t name;      // guess
    std::uint32_t size;      // guess
    std::int32_t partition;  // guess
};
static_assert(offsetof(PartitionConf, name) == 0x0);
static_assert(offsetof(PartitionConf, size) == 0x4);
static_assert(offsetof(PartitionConf, partition) == 0x8);
static_assert(sizeof(PartitionConf) == 0xC);

}  // namespace manager
