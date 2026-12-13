/** @file
  Persist the device's Verified-Boot / unlock state into the `devinfo` partition.

  On Qualcomm Android devices the `devinfo` partition holds the LK-style
  `struct device_info`, whose first 13 bytes are the magic "ANDROID-BOOT!"
  followed by one-byte flags. This driver locates the `devinfo` GPT partition
  by its label, reads the first block, verifies the magic, and (if needed)
  marks the device as unlocked and tampered, then writes the block back.

  Why this exists on flute: this is a custom-firmware port to the owner's own
  tablet. The bootloader is already unlocked (that is how `fastboot boot`
  loads these images), and the firmware is custom. This driver makes the
  persisted on-flash state reflect that reality so the rest of the boot chain
  sees a consistent unlocked/tampered device instead of reading stale factory
  state. It does NOT spoof a locked or "verified/green" state.

  Internal storage is normally only connected during the BDS boot phase, so a
  driver that waits passively never sees `devinfo` when the user stops at the
  boot menu. This driver therefore forces the storage stack to connect (at
  EndOfDxe and ReadyToBoot, and once at entry), then scans the resulting
  partitions. It talks only to the `devinfo` partition through standard
  BlockIo, carries no embedded platform memory map, and is idempotent.

  WARNING: this performs a PERSISTENT write to internal storage. It is gated by
  a magic-check (it refuses to touch a block that is not a device_info record)
  and only runs when this driver is included in the build. Remove its INF line
  from Include/DXE.inc to disable it.

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Uefi.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Protocol/BlockIo.h>
#include <Protocol/PartitionInfo.h>
#include <Guid/EventGroup.h>

//
// LK `struct device_info` layout (the record stored at the start of `devinfo`):
//   [0 .. 12]  CHAR8   magic[13]  = "ANDROID-BOOT!"
//   [13]       BOOLEAN is_unlocked
//   [14]       BOOLEAN is_tampered
//   [15]       BOOLEAN is_verified
//
#define DEVINFO_MAGIC            "ANDROID-BOOT!"
#define DEVINFO_MAGIC_SIZE       13
#define DEVINFO_OFF_IS_UNLOCKED  13
#define DEVINFO_OFF_IS_TAMPERED  14

//
// GPT label of the partition that holds the device_info record.
//
#define DEVINFO_PARTITION_LABEL  L"devinfo"

//
// Set both flags to reflect "unlocked + modified" (honest state for a custom
// firmware port). Set VBSTATE_SET_TAMPERED to 0 to touch only is_unlocked.
//
#define VBSTATE_SET_TAMPERED     1

//
// Outcome log level. The DEBUG build's print-error-level does not include
// DEBUG_INFO, so build a diagnostic image with -DVBSTATE_DIAG to make the
// outcome lines (and a header dump) show on the framebuffer console.
//
#ifdef VBSTATE_DIAG
#define VB_LOG  DEBUG_ERROR
#else
#define VB_LOG  DEBUG_INFO
#endif

STATIC BOOLEAN  mVbStateDone = FALSE;

/**
  Allocate a BlockIo-aligned buffer. Returns the usable (aligned) pointer in
  *Aligned and the pointer to free in *Raw.
**/
STATIC
EFI_STATUS
AllocIoBuffer (
  IN  UINT32  BlockSize,
  IN  UINT32  IoAlign,
  OUT VOID    **Aligned,
  OUT VOID    **Raw
  )
{
  UINTN  Addr;

  *Raw = AllocateZeroPool (BlockSize + ((IoAlign > 1) ? IoAlign : 0));
  if (*Raw == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  Addr = (UINTN)*Raw;
  if (IoAlign > 1) {
    Addr = (Addr + (IoAlign - 1)) & ~((UINTN)IoAlign - 1);
  }

  *Aligned = (VOID *)Addr;
  return EFI_SUCCESS;
}

/**
  Read the device_info block, verify the magic, set the unlock/tamper flags if
  needed, and write it back.
**/
STATIC
VOID
ApplyVbState (
  IN EFI_BLOCK_IO_PROTOCOL  *BlockIo
  )
{
  EFI_STATUS  Status;
  VOID        *Aligned;
  VOID        *Raw;
  UINT8       *Info;
  UINT32      BlockSize;

  if ((BlockIo->Media == NULL) || !BlockIo->Media->MediaPresent) {
    return;
  }

  BlockSize = BlockIo->Media->BlockSize;
  if (BlockSize < DEVINFO_OFF_IS_TAMPERED + 1) {
    return;
  }

  Status = AllocIoBuffer (BlockSize, BlockIo->Media->IoAlign, &Aligned, &Raw);
  if (EFI_ERROR (Status)) {
    return;
  }

  Info = (UINT8 *)Aligned;

  Status = BlockIo->ReadBlocks (BlockIo, BlockIo->Media->MediaId, 0, BlockSize, Info);
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "VbState: read devinfo failed - %r\n", Status));
    FreePool (Raw);
    return;
  }

  DEBUG ((
    VB_LOG,
    "VbState: devinfo blk0 = %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x | 0d=%02x 0e=%02x\n",
    Info[0], Info[1], Info[2], Info[3], Info[4], Info[5], Info[6],
    Info[7], Info[8], Info[9], Info[10], Info[11], Info[12],
    Info[DEVINFO_OFF_IS_UNLOCKED], Info[DEVINFO_OFF_IS_TAMPERED]
    ));

  if (CompareMem (Info, DEVINFO_MAGIC, DEVINFO_MAGIC_SIZE) != 0) {
    //
    // Not a device_info record - refuse to touch it, never corrupt the block.
    //
    DEBUG ((DEBUG_WARN, "VbState: devinfo magic mismatch, leaving block untouched\n"));
    mVbStateDone = TRUE;
    FreePool (Raw);
    return;
  }

  DEBUG ((VB_LOG, "VbState: devinfo found (is_unlocked=%u is_tampered=%u)\n",
    Info[DEVINFO_OFF_IS_UNLOCKED], Info[DEVINFO_OFF_IS_TAMPERED]));

  if ((Info[DEVINFO_OFF_IS_UNLOCKED] == 1) &&
      (!VBSTATE_SET_TAMPERED || (Info[DEVINFO_OFF_IS_TAMPERED] == 1)))
  {
    DEBUG ((VB_LOG, "VbState: already applied, nothing to write\n"));
    mVbStateDone = TRUE;
    FreePool (Raw);
    return;
  }

  if (BlockIo->Media->ReadOnly) {
    DEBUG ((DEBUG_ERROR, "VbState: devinfo is read-only, cannot persist\n"));
    FreePool (Raw);
    return;
  }

  Info[DEVINFO_OFF_IS_UNLOCKED] = 1;
#if VBSTATE_SET_TAMPERED
  Info[DEVINFO_OFF_IS_TAMPERED] = 1;
#endif

  Status = BlockIo->WriteBlocks (BlockIo, BlockIo->Media->MediaId, 0, BlockSize, Info);
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "VbState: write devinfo failed - %r\n", Status));
    FreePool (Raw);
    return;
  }

  BlockIo->FlushBlocks (BlockIo);
  DEBUG ((VB_LOG, "VbState: devinfo updated and flushed (unlocked/tampered)\n"));
  mVbStateDone = TRUE;

  FreePool (Raw);
}

/**
  Case-insensitive test: does the GPT partition name equal "devinfo" (allowing
  a suffix such as _a/_b)?
**/
STATIC
BOOLEAN
IsDevinfoName (
  IN CONST CHAR16  *Name
  )
{
  CONST CHAR16  *Want;
  CHAR16        a;
  CHAR16        b;

  Want = DEVINFO_PARTITION_LABEL;
  while (*Want != 0) {
    a = *Name;
    b = *Want;
    if ((a >= L'A') && (a <= L'Z')) {
      a = (CHAR16)(a + 0x20);
    }

    if ((b >= L'A') && (b <= L'Z')) {
      b = (CHAR16)(b + 0x20);
    }

    if (a != b) {
      return FALSE;
    }

    Name++;
    Want++;
  }

  return TRUE;
}

/**
  Inspect one PartitionInfo handle; if it is the GPT `devinfo` partition, open
  its BlockIo and apply the VB state.
**/
STATIC
VOID
InspectHandle (
  IN EFI_HANDLE  Handle
  )
{
  EFI_STATUS                   Status;
  EFI_PARTITION_INFO_PROTOCOL  *PartInfo;
  EFI_BLOCK_IO_PROTOCOL        *BlockIo;

  Status = gBS->HandleProtocol (Handle, &gEfiPartitionInfoProtocolGuid, (VOID **)&PartInfo);
  if (EFI_ERROR (Status) || (PartInfo->Type != PARTITION_TYPE_GPT)) {
    return;
  }

  if (!IsDevinfoName (PartInfo->Info.Gpt.PartitionName)) {
    return;
  }

  Status = gBS->HandleProtocol (Handle, &gEfiBlockIoProtocolGuid, (VOID **)&BlockIo);
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_WARN, "VbState: devinfo has no BlockIo - %r\n", Status));
    return;
  }

  ApplyVbState (BlockIo);
}

/**
  Force the whole handle database to connect, so the UFS controller and its GPT
  partitions are enumerated even when we stopped at the boot menu.
**/
STATIC
VOID
ConnectAll (
  VOID
  )
{
  EFI_STATUS  Status;
  EFI_HANDLE  *Handles;
  UINTN       Count;
  UINTN       Index;

  Status = gBS->LocateHandleBuffer (AllHandles, NULL, NULL, &Count, &Handles);
  if (EFI_ERROR (Status)) {
    return;
  }

  for (Index = 0; Index < Count; Index++) {
    gBS->ConnectController (Handles[Index], NULL, NULL, TRUE);
  }

  FreePool (Handles);
}

/**
  Scan every currently-present PartitionInfo handle for `devinfo`.
**/
STATIC
VOID
ScanAllPartitions (
  VOID
  )
{
  EFI_STATUS  Status;
  EFI_HANDLE  *Handles;
  UINTN       Count;
  UINTN       Index;

  Status = gBS->LocateHandleBuffer (ByProtocol, &gEfiPartitionInfoProtocolGuid, NULL, &Count, &Handles);
  if (EFI_ERROR (Status)) {
    DEBUG ((VB_LOG, "VbState: no PartitionInfo handles yet\n"));
    return;
  }

  DEBUG ((VB_LOG, "VbState: scanning %u partitions for devinfo\n", (UINT32)Count));

  for (Index = 0; (Index < Count) && !mVbStateDone; Index++) {
    InspectHandle (Handles[Index]);
  }

  FreePool (Handles);
}

/**
  Connect storage then scan. Used at entry and from event callbacks.
**/
STATIC
VOID
ConnectAndScan (
  VOID
  )
{
  if (mVbStateDone) {
    return;
  }

  ConnectAll ();
  ScanAllPartitions ();
}

STATIC
VOID
EFIAPI
VbStateEvent (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  ConnectAndScan ();
}

/**
  Entry point. Try once now, and arrange to try again at EndOfDxe and
  ReadyToBoot, by which point the storage stack is certainly up.
**/
EFI_STATUS
EFIAPI
VbStateDxeEntry (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_EVENT  Event;

  gBS->CreateEventEx (
         EVT_NOTIFY_SIGNAL,
         TPL_CALLBACK,
         VbStateEvent,
         NULL,
         &gEfiEndOfDxeEventGroupGuid,
         &Event
         );

  gBS->CreateEventEx (
         EVT_NOTIFY_SIGNAL,
         TPL_CALLBACK,
         VbStateEvent,
         NULL,
         &gEfiEventReadyToBootGuid,
         &Event
         );

  ConnectAndScan ();

  return EFI_SUCCESS;
}
