#pragma once

#ifndef WIN32_NO_STATUS
#define WIN32_NO_STATUS

#ifndef UMDF_USING_NTSTATUS
#define UMDF_USING_NTSTATUS
#endif

#ifndef PHNT_VERSION
#define PHNT_VERSION 100
#endif

#include "phnt_windows.h"
#include "phnt.h"
#undef WIN32_NO_STATUS
#include <ntstatus.h>
#endif

#ifndef STATUS_ALREADY_INITIALIZED
#define STATUS_ALREADY_INITIALIZED ((NTSTATUS)0xC000011BL)
#endif

#ifndef _MSC_VER
#define RtlInitializeSRWLock       InitializeSRWLock
#define RtlAcquireSRWLockExclusive AcquireSRWLockExclusive
#define RtlReleaseSRWLockExclusive ReleaseSRWLockExclusive
#define RtlAcquireSRWLockShared    AcquireSRWLockShared
#define RtlReleaseSRWLockShared    ReleaseSRWLockShared
#endif

//
// Determine whether to use MmpTls(1) or LdrpTls(0)
//
#ifndef MMPP_USE_TLS
#define MMPP_USE_TLS 0
#endif

// offsetof()
#include <cstddef>

#include "MmpSehCompat.h"

//memory module base support
#include "MemoryModule.h"

//import table support
#include "ImportTable.h"

//LDR_DATA_TABLE_ENTRY
#include "LdrEntry.h"

//rtl inverted function table for exception handling
#include "InvertedFunctionTable.h"

//base address index
#include "BaseAddressIndex.h"

//tls support
#include "MmpTls.h"

//DotNet support
#include "MmpDotNet.h"

//MemoryModulePP api interface
#include "Loader.h"

//utils
#include "Utils.h"

//global data
#include "MmpGlobalData.h"