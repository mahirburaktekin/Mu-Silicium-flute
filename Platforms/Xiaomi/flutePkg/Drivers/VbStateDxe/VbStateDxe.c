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

  Unlike the earlier donor `VbStateProbeDxe` (removed during bring-up), this
  driver talks only to the `devinfo` partition through standard BlockIo. It
  carries no embedded platform memory map, so it cannot disturb display or
  reserved-region setup. It is idempotent: if the flags are already set it
  writes nothing.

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

//
// LK `struct device_info` layout (the record stored at the start of `devinfo`):
//   [0 .. 12]  CHAR8   magic[13]  = "ANDROID-BOOT!"
//   [13]       BOOLEAN is_unlocked
//   [14]       BOOLEAN is_tampered
//   [15]       BOOLEAN is_verified
//   ...        (panel id, versions, verity mode, ...)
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

STATIC BOOLEAN    mVbStateDone = FALSE;
STATIC EFI_EVENT  mVbStateNotifyEvent = NULL;
STATIC VOID       *mVbStateNotifyReg  = NULL;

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
  UINTN  Slack;
  UINTN  Addr;

  Slack = (IoAlign > 1) ? IoAlign : 0;
  *Raw  = AllocateZeroPool (BlockSize + Slack);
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
  Read the device_info block from a devinfo BlockIo handle, verify the magic,
  set the unlock/tamper flags if they are not already set, and write it back.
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
    DEBUG ((DEBUG_WARN, "VbState: devinfo media not present\n"));
    return;
  }

  BlockSize = BlockIo->Media->BlockSize;
  if (BlockSize < DEVINFO_OFF_IS_TAMPERED + 1) {
    DEBUG ((DEBUG_WARN, "VbState: block size %u too small\n", BlockSize));
    return;
  }

  Status = AllocIoBuffer (BlockSize, BlockIo->Media->IoAlign, &Aligned, &Raw);
  if (EFI_ERROR (Status)) {
    return;
  }

  Info   = (UINT8 *)Aligned;

  //
  // The device_info record lives in the first block of the partition (LBA 0
  // relative to this BlockIo, which PartitionDxe scopes to the partition).
  //
  Status = BlockIo->ReadBlocks (
                      BlockIo,
                      BlockIo->Media->MediaId,
                      0,
                      BlockSize,
                      Info
                      );
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "VbState: read devinfo failed - %r\n", Status));
    FreePool (Raw);
    return;
  }

  if (CompareMem (Info, DEVINFO_MAGIC, DEVINFO_MAGIC_SIZE) != 0) {
    //
    // Not a device_info record - refuse to touch it, never corrupt the block.
    //
    DEBUG ((DEBUG_WARN, "VbState: devinfo magic mismatch, leaving block untouched\n"));
    FreePool (Raw);
    return;
  }

  DEBUG ((
    DEBUG_INFO,
    "VbState: devinfo found (is_unlocked=%u is_tampered=%u)\n",
    Info[DEVINFO_OFF_IS_UNLOCKED],
    Info[DEVINFO_OFF_IS_TAMPERED]
    ));

  //
  // Idempotent: if already in the target state, do not write.
  //
  if ((Info[DEVINFO_OFF_IS_UNLOCKED] == 1) &&
      (!VBSTATE_SET_TAMPERED || (Info[DEVINFO_OFF_IS_TAMPERED] == 1)))
  {
    DEBUG ((DEBUG_INFO, "VbState: already applied, nothing to write\n"));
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

  Status = BlockIo->WriteBlocks (
                      BlockIo,
                      BlockIo->Media->MediaId,
                      0,
                      BlockSize,
                      Info
                      );
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "VbState: write devinfo failed - %r\n", Status));
    FreePool (Raw);
    return;
  }

  BlockIo->FlushBlocks (BlockIo);
  DEBUG ((DEBUG_INFO, "VbState: devinfo updated and flushed (unlocked/tampered)\n"));
  mVbStateDone = TRUE;

  FreePool (Raw);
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

  Status = gBS->HandleProtocol (
                  Handle,
                  &gEfiPartitionInfoProtocolGuid,
                  (VOID **)&PartInfo
                  );
  if (EFI_ERROR (Status) || (PartInfo->Type != PARTITION_TYPE_GPT)) {
    return;
  }

  if (StrnCmp (
        PartInfo->Info.Gpt.PartitionName,
        DEVINFO_PARTITION_LABEL,
        StrLen (DEVINFO_PARTITION_LABEL)
        ) != 0)
  {
    return;
  }

  Status = gBS->HandleProtocol (
                  Handle,
                  &gEfiBlockIoProtocolGuid,
                  (VOID **)&BlockIo
                  );
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_WARN, "VbState: devinfo has no BlockIo - %r\n", Status));
    return;
  }

  ApplyVbState (BlockIo);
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

  Status = gBS->LocateHandleBuffer (
                  ByProtocol,
                  &gEfiPartitionInfoProtocolGuid,
                  NULL,
                  &Count,
                  &Handles
                  );
  if (EFI_ERROR (Status)) {
    return;
  }

  for (Index = 0; (Index < Count) && !mVbStateDone; Index++) {
    InspectHandle (Handles[Index]);
  }

  FreePool (Handles);
}

/**
  Notification fired as PartitionInfo handles appear (partitions are often
  enumerated late, during the BDS connect phase).
**/
STATIC
VOID
EFIAPI
PartitionNotify (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  if (mVbStateDone) {
    return;
  }

  ScanAllPartitions ();

  if (mVbStateDone && (mVbStateNotifyEvent != NULL)) {
    gBS->CloseEvent (mVbStateNotifyEvent);
    mVbStateNotifyEvent = NULL;
  }
}

/**
  Entry point. Register for PartitionInfo arrivals and sweep any that already
  exist.
**/
EFI_STATUS
EFIAPI
VbStateDxeEntry (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS  Status;

  Status = gBS->CreateEvent (
                  EVT_NOTIFY_SIGNAL,
                  TPL_CALLBACK,
                  PartitionNotify,
                  NULL,
                  &mVbStateNotifyEvent
                  );
  if (!EFI_ERROR (Status)) {
    Status = gBS->RegisterProtocolNotify (
                    &gEfiPartitionInfoProtocolGuid,
                    mVbStateNotifyEvent,
                    &mVbStateNotifyReg
                    );
    if (EFI_ERROR (Status)) {
      gBS->CloseEvent (mVbStateNotifyEvent);
      mVbStateNotifyEvent = NULL;
    }
  }

  //
  // Handle partitions that were already enumerated before we registered.
  //
  ScanAllPartitions ();

  if (mVbStateDone && (mVbStateNotifyEvent != NULL)) {
    gBS->CloseEvent (mVbStateNotifyEvent);
    mVbStateNotifyEvent = NULL;
  }

  return EFI_SUCCESS;
}
