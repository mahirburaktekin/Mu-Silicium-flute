# VbStateDxe

Persists the device's Verified-Boot / unlock state into the `devinfo` partition.

This is the clean, flute-specific replacement for the donor `VbStateProbeDxe`
that was tried and removed during bring-up (see `FLUTE_PORT.md` §7). That donor
driver carried peridot's (SM8635) platform memory map and disturbed display /
reserved-region setup. This driver does not: it touches **only** the `devinfo`
partition through standard `EFI_BLOCK_IO_PROTOCOL`.

## What it does

The `devinfo` partition stores the LK-style `struct device_info`, which begins
with the 13-byte magic `ANDROID-BOOT!` followed by one-byte flags:

| offset | field        |
|--------|--------------|
| 0..12  | magic `ANDROID-BOOT!` |
| 13     | `is_unlocked` |
| 14     | `is_tampered` |
| 15     | `is_verified` |

On startup the driver:

1. Finds the GPT partition labelled `devinfo` (via `EFI_PARTITION_INFO_PROTOCOL`),
   registering for late partition arrivals so it also catches partitions that
   appear during the BDS connect phase.
2. Reads the first block and **verifies the `ANDROID-BOOT!` magic** — if the
   magic is absent it writes nothing, so it can never corrupt an unexpected block.
3. Sets `is_unlocked = 1` and `is_tampered = 1`, then writes the block back and
   flushes.

It is **idempotent**: if the flags are already set it performs no write.

This reflects the device's real state — the bootloader is unlocked (required to
`fastboot boot` these images) and the firmware is custom. It does **not** spoof a
locked or "verified / green" boot state. To set only `is_unlocked`, change
`VBSTATE_SET_TAMPERED` to `0` in `VbStateDxe.c`.

## ⚠️ Persistent write

Unlike the rest of this port, this driver **writes to internal storage** and the
change survives reboot. It is safe-by-construction (magic check + idempotent +
honours the BlockIo `ReadOnly` flag), but it is still a persistent change.

**To disable it**, remove its `INF` line from
`Platforms/Xiaomi/flutePkg/Include/DXE.inc`. It is intentionally placed after the
storage stack (UFS / DiskIo / PartitionDxe) so the `devinfo` partition exists by
the time it runs.

Watch the DEBUG log for `VbState:` lines to see what it did.
