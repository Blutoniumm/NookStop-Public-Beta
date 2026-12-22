/*
 * NookStop documented dmnt:cht client interface.
 * Copyright (C) 2026 Blutoniumm
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * This file is an independent, minimal client for the documented dmnt:cht
 * service interface. It uses libnx for service-session and IPC transport.
 */
#pragma once

#include <switch.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    u64 base;
    u64 size;
} NsDmntMemoryRegion;

typedef struct {
    u64 process_id;
    u64 title_id;
    NsDmntMemoryRegion main_nso_extents;
    NsDmntMemoryRegion heap_extents;
    NsDmntMemoryRegion alias_extents;
    NsDmntMemoryRegion address_space_extents;
    u8 main_nso_build_id[0x20];
} NsDmntProcessMetadata;

typedef char NsDmntMetadataSizeCheck[(sizeof(NsDmntProcessMetadata) == 0x70) ? 1 : -1];

Result nsDmntInitialize(void);
void nsDmntExit(void);
Result nsDmntForceOpenProcess(void);
Result nsDmntGetProcessMetadata(NsDmntProcessMetadata *out_metadata);
Result nsDmntReadProcessMemory(u64 address, void *buffer, size_t size);

#ifdef __cplusplus
}
#endif
