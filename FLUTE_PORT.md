# Xiaomi Redmi Pad 2 Pro (flute) — Mu-Silicium UEFI Port

SoC: **Qualcomm SM7635** (codename *milos* / Volcano, Snapdragon 7s Gen 3 / 7s Gen 4).
Codename: **flute**. Package: `Platforms/Xiaomi/flutePkg`, silicon support `Silicon/Qualcomm/MilosPkg`.

> Status: **bring-up**. The firmware boots to BDS (menu + boot flow) via `fastboot boot`.
> Display, internal storage (UFS), PMIC, hardware keys/menu and the USB stack are up.
> No OS boots yet (no bootable Linux/Windows installed; ACPI is minimal).

This is a hobbyist port to the owner's own device. All work is tested only through the
temporary `fastboot boot` path (RAM only, nothing flashed), so every test is non-destructive.

---

## How to build

```bash
# deps + submodules (heavy toolchain comes from upstream Project Silicium)
git submodule update --init --recursive --depth 1
export CLANGPDB_AARCH64_PREFIX=aarch64-linux-gnu-
python3 build_uefi.py -d flute -r DEBUG     # or -r RELEASE
```

Output: `Mu-flute.img` (Android boot image, header v4, UEFI FD + BootShim + appended DTB).

## How to run (non-destructive)

```bash
fastboot boot Mu-flute.img
```

Hold **Volume Up** from the moment `fastboot` prints `OKAY` and keep holding until the
menu appears (the key is checked late in BDS, after all drivers load).

Pre-built `RELEASE` images are attached to the GitHub **Releases** of this repo.

---

## What works

| Block | State | Notes |
|---|---|---|
| Display / framebuffer | ✅ | 1600×2560×32, stock panel XMLs (`Panel_P83_*` wqxga) |
| Internal storage (UFS) | ✅ | needed a UFSDxe wake patch (see below) |
| PMIC | ✅ | eng-ROM `PmicDxe` + one BDS-time function stubbed |
| Keys + Boot menu | ✅ | `ButtonsDxe` (SPMI core 0x0C400000 / obsrvr 0x0C440000) |
| USB stack | ⚠️ loaded | Type-C attach detected; USB-storage over OTG not yet verified |
| ACPI | ⚠️ minimal | Palawan static tables + `DSDT_Minimal`; enough to install tables, not full HW |
| Charging / fuel gauge | ❌ | not brought up yet |
| OS boot (Linux/Windows) | ❌ | needs OTG boot media (Linux) or a full DSDT (Windows) |

---

## Problems hit and how they were solved

### 1. First boot — synchronous external abort at SPMI (FAR 0x0C74F008)
The Gunyah hypervisor blocks some SPMI channels. Vendor DXE drivers that touch them abort.
**Fix:** binary-patch `SPMIDxe` (and `ClockDxe`) to no-op the blocked accesses
(`mov w0,#0; ret`), located by masked ARM64 instruction signatures, branch targets recomputed
per binary. This mirrors how the SM7635 `asteroids` reference handles the same block.

### 2. PmicDxe hang
Stock `PmicDxe` hangs during init on this build.
**Fix:** use the **engineering-ROM** `PmicDxe`, which completes init, then stub the single
protocol callback at offset `0x394c` that is invoked during BDS and touches a Gunyah-blocked
SPMI channel (`mov w0,#0; ret`). PMIC then initializes and the SD-card
"Failed to enable voltage regulator" error disappears.

### 3. UFSDxe ASSERT — SCSI sense 02/04/02 ("LU not ready, initializing command required")
The full 4-site UFS patch from a donor device does **not** carry over to SM7635.
**Fix:** apply only the wake path — `UFSDxe` site at `0xa468` is redirected to issue a
SCSI **START STOP UNIT** (opcode 0x1B) to the Device W-LUN (0xD0) with power condition
ACTIVE. That single "sleep → wake" patch brings the LU up; the gear-wakeup part of the donor
patch breaks this build and is left out. After this, UEFI reads the internal partitions
(`Installed Fat filesystem …`, `[Bds]Booting Internal Storage`).

### 4. Bring-up list / early crashes in vendor consumers
Keymaster/QseeCom, FeatureEnabler, PIL, vendor USB and GLink drivers crash or reboot early.
**Fix:** adopt the SM7635 `asteroids` bring-up disable list (PMIC consumers, UFS gear wakeup,
FeatureEnabler/PIL/PILProxy, vendor USB, GLink) during bring-up, then re-enable piece by piece
once the base boots. The device reaches BDS ("Failed to Find an Operating System" — expected).

### 5. Keys / menu didn't come up
`SetupKeypad: Failed to Locate STI Device Path`.
**Fix:** enable stock `ButtonsDxe`. Keys and the boot menu then work (hold Vol+).

### 6. Build issues (environment)
- `mu_nasm` ext-dep blocked (pkgs.dev.azure.com not reachable) → NASM not needed for AArch64, scope disabled locally.
- `BaseFdtLib` missing → `git submodule update --init --recursive` in `Mu_Basecore` + `Common/*`.
- Append-DTB required a merged `Resources/DTBs/flute.dtb` (VolcanoP base + flute overlay via `fdtoverlay`).

### 7. A driver pulled from a same-family (peridot / SM8635) dump
`VbStateProbeDxe` (donor, peridot / SM8635) was tried but **removed**: it embedded peridot's
memory map and broke the logo/menu on flute.

It has been replaced by a clean flute-specific driver, `VbStateDxe`
(`Platforms/Xiaomi/flutePkg/Drivers/VbStateDxe/`). It persists the device's unlock/tamper
state into the `devinfo` partition using only standard BlockIo — no embedded memory map, so it
does not disturb display/reserved setup. It verifies the `ANDROID-BOOT!` magic before writing,
is idempotent, and honours the BlockIo read-only flag. This is a **persistent** write (the one
exception to the otherwise RAM-only, non-destructive test flow); it reflects the device's real
state (unlocked + custom firmware) and does not spoof a locked/verified state. Remove its line
from `Include/DXE.inc` to disable. See that driver's `README.md`.

---

## Key SoC facts (SM7635 / milos)

- GIC distributor `0x17100000`, redistributor base `0x17180000`, 8 cores / 3 clusters.
  (Matches the shared `Palawan` ACPI MADT exactly — SM7635 and SM8635 share GIC layout.)
- Qualcomm UEFI package name: **MilosLAA**. `msm-id 0x2c8` (VolcanoP).
- Firmware branch: `BOOT.MXF.2.1-…-LANAI`.
- Memory map rebuilt from the stock `xbl_config` DTB `qcom,uefimem` node (see `MemoryMapLib`).
- MDP SMMU streams detached in `PlatformSecLib`: `{ 0x1C00, 0x1C02 }`.

---

## What's pending / next

1. **USB over OTG** — verify a FAT32 stick enumerates (port is currently device-mode when on a PC cable; host mode needs OTG).
2. **Linux from USB** — boot a generic ARM64 distro from the stick (the distro brings its own DTB; no in-UEFI DTB needed for Linux). SM7635 mainline enablement is landing via Fairphone 6.
3. **ACPI for Windows** — the DSDT is minimal (CPUs + core devices only). Touch, USB, storage, battery device nodes must be added (long, device-specific).
4. **Charging / fuel gauge** bring-up (`PmicGlinkDxe`, `QcomChargerDxeLA`, `ChargerExDxe` exist in stock, currently disabled).
5. Persisting the firmware (`fastboot flash boot`) is intentionally **not** done during bring-up — keep a stock `boot.img` backup before any such step, and have an EDL recovery path.
