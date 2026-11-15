#include "pebble_process_info.h"
#include "src/resource_ids.auto.h"

const PebbleProcessInfo __pbl_app_info __attribute__((__section__(".pbl_header"), __used__)) = {
  .header = "PBLAPP",
  .struct_version = { PROCESS_INFO_CURRENT_STRUCT_VERSION_MAJOR, PROCESS_INFO_CURRENT_STRUCT_VERSION_MINOR },
  .sdk_version = { PROCESS_INFO_CURRENT_SDK_VERSION_MAJOR, PROCESS_INFO_CURRENT_SDK_VERSION_MINOR },
  .process_version = { 1, 0 },
  .load_size = 0xb6b6,
  .offset = 0xb6b6b6b6,
  .crc = 0xb6b6b6b6,
  .name = "LCARS Telemetry",
  .company = "Buck",
  .icon_resource_id = DEFAULT_MENU_ICON,
  .sym_table_addr = 0xA7A7A7A7,
  .flags = PROCESS_INFO_WATCH_FACE | PROCESS_INFO_PLATFORM_GABBRO,
  .num_reloc_entries = 0xdeadcafe,
  .uuid = { 0xE4, 0xB8, 0xC1, 0xA2, 0x7F, 0x3D, 0x4E, 0x9B, 0x9A, 0x1C, 0x5D, 0x2F, 0x8E, 0x6B, 0x3A, 0x10 },
  .virtual_size = 0xb6b6
};
