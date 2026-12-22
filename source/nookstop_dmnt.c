/*
 * NookStop documented dmnt:cht client.
 * Copyright (C) 2026 Blutoniumm
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Independently implemented using the published dmnt:cht command interface
 * and libnx IPC primitives. No upstream client implementation is included.
 */
#define NX_SERVICE_ASSUME_NON_DOMAIN
#include <switch.h>
#include "nookstop_dmnt.h"

static Service g_nsDmntService;
static bool g_nsDmntInitialized;

Result nsDmntInitialize(void)
{
    if (g_nsDmntInitialized)
        return 0;

    Result rc = smGetService(&g_nsDmntService, "dmnt:cht");
    if (R_SUCCEEDED(rc))
        g_nsDmntInitialized = true;
    return rc;
}

void nsDmntExit(void)
{
    if (g_nsDmntInitialized) {
        serviceClose(&g_nsDmntService);
        g_nsDmntInitialized = false;
    }
}

Result nsDmntForceOpenProcess(void)
{
    if (!g_nsDmntInitialized)
        return MAKERESULT(Module_Libnx, LibnxError_NotInitialized);

    /* dmnt:cht command 65003: ForceOpenCheatProcess(). */
    return serviceDispatch(&g_nsDmntService, 65003);
}

Result nsDmntGetProcessMetadata(NsDmntProcessMetadata *out_metadata)
{
    if (!g_nsDmntInitialized)
        return MAKERESULT(Module_Libnx, LibnxError_NotInitialized);
    if (!out_metadata)
        return MAKERESULT(Module_Libnx, LibnxError_BadInput);

    /* dmnt:cht command 65002: GetCheatProcessMetadata(). */
    return serviceDispatchOut(&g_nsDmntService, 65002, *out_metadata);
}

Result nsDmntReadProcessMemory(u64 address, void *buffer, size_t size)
{
    if (!g_nsDmntInitialized)
        return MAKERESULT(Module_Libnx, LibnxError_NotInitialized);
    if (!buffer && size)
        return MAKERESULT(Module_Libnx, LibnxError_BadInput);
    if (!size)
        return 0;

    const struct {
        u64 address;
        u64 size;
    } request = { address, (u64)size };

    /* dmnt:cht command 65102: ReadCheatProcessMemory(). */
    return serviceDispatchIn(&g_nsDmntService, 65102, request,
        .buffer_attrs = { SfBufferAttr_Out | SfBufferAttr_HipcMapAlias },
        .buffers = { { buffer, size } },
    );
}
