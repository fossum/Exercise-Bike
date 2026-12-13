# Echelon EX5-S 22" Tablet — Kiosk Escape, ADB & Root Guide

Step-by-step reference for breaking out of the Echelon kiosk on the **EX5-S 22"** Android touchscreen console, enabling USB Debugging (ADB), and using its built-in root access (`su 0`).

> **Warning:** Do **not** accept Echelon app or firmware updates. Newer updates aggressively lock down kiosk escape paths and enforce stricter server check-ins.

---

## Device & Firmware Profile

Observed on the EX5-S 22" console:

| Property | Value |
| --- | --- |
| SoC / Hardware | Rockchip RK3288 (`rk30board`, `armv7l` / `armeabi-v7a`) |
| Board / Product | `rk3288_mtb818` (bootloader product: `evb_rk3288`) |
| Bootloader | `U-Boot 2017.09` |
| Kernel | `Linux 4.4.185` (`#31 SMP PREEMPT Tue Dec 17 15:21:35 CST 2024`) |
| Android Version | Android 9 (Pie), security patch `2022-01-05` |
| Build Fingerprint | `rockchip/rk3288_mtb818/rk3288_mtb818:9/PI/lucas01200900:userdebug/test-keys` |
| SELinux Mode | `Permissive` |
| Built-in Root | `/system/xbin/su` (AOSP `userdebug` setuid binary — `su 0 <cmd>`) |
| USB ID (MTP only) | `2207:0001` (`Fuzhou Rockchip Electronics Company rk3288_mtb818`) |
| USB ID (MTP + ADB) | `2207:0006` (`Fuzhou Rockchip Electronics Company rk3288_mtb818`) |
| USB ID (Fastboot) | `18d1:d00d` (`Google Inc. ... fastboot`) |

### Key Installed Packages

| Package | Role |
| --- | --- |
| `com.viatek.fitnation.echelon_android` | Echelon kiosk fitness app |
| `com.echelonfit.echelon_21_updater` | Echelon auto-updater (prompts to update on boot) |
| `android.rockchip.update.service` | Rockchip OTA update service |
| `com.android.launcher3` | Standard AOSP Android home launcher (pre-installed) |

---

## Step 1: Escape the Echelon Kiosk into Android Settings

On this firmware, the common 5-tap corner tricks, tapping the `e` logo, USB keyboard hotkeys (`Win + I`, `Alt + Tab`), `Print Screen` notification tap, `Wi-Fi Settings` popup, and `Help` screen do **not** open Android Settings.

The working escape uses the **AOSP on-screen keyboard**:

1. Boot the tablet normally and **dismiss/cancel** any app update prompt.
2. From the **"Ready to sign up"** screen, tap **Sign in** (or open **Wi-Fi Settings** and tap a password-protected network) to reach any screen with a text input field.
3. Tap a text field so the **on-screen keyboard** appears.
4. **Press and hold the comma (`,`) key** (next to `?123`) until the **⚙️ gear icon** pops up, then slide onto the gear icon and release.
   - This opens **`Android Keyboard Settings (AOSP)`**, breaking out of the Echelon kiosk.
5. Tap **`Text correction`** → **`Personal dictionary`** (which launches the real Android Settings app), then navigate back/search into main **Android Settings**.

---

## Step 2: Enable USB Debugging (ADB)

Inside **Android Settings**:

1. Go to **System** → **About tablet**.
2. Tap **Build number** **7 times** until it says *"You are now a developer!"*
3. Go back to **System** → **Developer options**.
4. Turn **USB debugging** **ON**.
5. Connect the tablet to your Linux PC via USB (OTG/data port).
   - When the tablet switches from MTP-only (`2207:0001`) to MTP+ADB (`2207:0006`), an **"Allow USB debugging?"** dialog appears on the tablet.
   - Check **Always allow from this computer** and tap **OK**.
6. Verify from your PC:
   ```bash
   adb devices -l
   ```
   Expected output:
   ```text
   152C109376             device usb:1-3 product:rk3288_mtb818 model:rk3288_mtb818 device:rk3288_mtb818
   ```

---

## Step 3: Using Root Access (`su 0`)

Because this firmware is an AOSP **`userdebug`** build with SELinux set to **Permissive**, full root is already built in at `/system/xbin/su` — no custom recovery or boot image exploit is required for root shell access.

### Important AOSP `su` Syntax Quirks

- `adb root` will print `adbd cannot run as root in production builds` — this is normal on this build; use `su` inside `adb shell` instead.
- `su -c "..."` will fail with `su: invalid uid/gid '-c'`. AOSP `su` takes a numeric UID (`0` for root) as its first argument:

```bash
# Run a single command as root
adb shell "su 0 id"
# -> uid=0(root) gid=0(root) ... context=u:r:su:s0

# Open an interactive root shell
adb shell
su 0 sh
```

---

## Step 4: Recommended Post-Root Actions

### 1. Back Up Critical Partitions First

Before modifying system or boot partitions, dump `boot`, `vbmeta`, and `recovery` to your PC (for example, `~/ex5s-backups/`, outside the git repository):

```bash
mkdir -p ~/ex5s-backups

adb shell "su 0 dd if=/dev/block/by-name/boot of=/sdcard/boot_stock.img && \
           su 0 dd if=/dev/block/by-name/vbmeta of=/sdcard/vbmeta_stock.img && \
           su 0 dd if=/dev/block/by-name/recovery of=/sdcard/recovery_stock.img"

adb pull /sdcard/boot_stock.img ~/ex5s-backups/
adb pull /sdcard/vbmeta_stock.img ~/ex5s-backups/
adb pull /sdcard/recovery_stock.img ~/ex5s-backups/

# Clean up temporary dumps on the tablet
adb shell "rm -f /sdcard/boot_stock.img /sdcard/vbmeta_stock.img /sdcard/recovery_stock.img"

sha256sum ~/ex5s-backups/*_stock.img
```

Verified stock image hashes from this unit (`rockchip/rk3288_mtb818/rk3288_mtb818:9/PI/lucas01200900:userdebug/test-keys`):

| File | Size | SHA-256 |
| --- | --- | --- |
| `boot_stock.img` | 32 MB (`33554432` B) | `01353630ae326958354455324c63d64777e8bb643e230742eb1179201c36c698` |
| `vbmeta_stock.img` | 1 MB (`1048576` B) | `76ff77959f2451ee3838de5b2d90a0e21017345cac4f7ce56c9da7a630edc752` |
| `recovery_stock.img` | 64 MB (`67108864` B) | `3be04e08aef05c91de6bbe9df56f245f4b0b646d8ace4b99bb7a48601ed5b7eb` |

### 2. Remove Echelon Device Owner & Disable Kiosk / Updater

Attempting to disable `com.echelonfit.echelon_21_updater` directly fails with `SecurityException: Cannot disable a protected package` because it is registered as Android **Device Owner** (`com.echelonfit.echelon_21_updater/.DevAdminReceiver`, APK at `/oem/bundled_uninstall_back-app/echelon-updater-1.0.7/echelon-updater-1.0.7.apk`).

Because it has `testOnlyAdmin=true`, you can cleanly remove its Device Owner status with `dpm remove-active-admin`, then disable all three Echelon/OTA packages:

```bash
# 1. Remove Echelon Updater as Device Owner
adb shell "su 0 dpm remove-active-admin --user 0 com.echelonfit.echelon_21_updater/.DevAdminReceiver"
# -> Success: Admin removed ComponentInfo{com.echelonfit.echelon_21_updater/com.echelonfit.echelon_21_updater.DevAdminReceiver}

# 2. Disable Echelon updater, Echelon kiosk app, and Rockchip OTA service
adb shell "su 0 pm disable-user --user 0 com.echelonfit.echelon_21_updater"
adb shell "su 0 pm disable-user --user 0 com.viatek.fitnation.echelon_android"
adb shell "su 0 pm disable-user --user 0 android.rockchip.update.service"

# 3. Restore the Android status bar & navigation bar (Back / Home / Recents)
# Echelon sets `policy_control=immersive.full=*` and Rockchip `persist.sys.NavigationBar=1` / `persist.sys.StatusBar=1` (1 = hidden, 0 = visible).
adb shell "su 0 settings delete global policy_control && \
           su 0 setprop persist.sys.NavigationBar 0 && \
           su 0 setprop persist.sys.StatusBar 0"

# 4. Verify the default HOME launcher is now stock Android Launcher3
adb shell "cmd package resolve-activity --brief -a android.intent.action.MAIN -c android.intent.category.HOME"
# -> com.android.launcher3/.Launcher (isDefault=true)

# 5. Reboot to apply the persistent system bar properties and boot straight into Launcher3
adb reboot
```

> **Reversible:** `pm disable-user` does not delete the APKs. Any of the packages above can be restored with `adb shell "su 0 pm enable <package>"`.

### 3. Sideload Apps

```bash
adb install /path/to/app.apk
```

### 4. App-Level Root (Optional — Magisk)

Built-in AOSP `/system/xbin/su` only grants root to `shell` (`adb`) and `root`, not to third-party Android apps. If you need Android apps to request root:

1. Use the `boot_stock.img` backup from above.
2. Patch `boot_stock.img` with the Magisk app.
3. Flash the patched boot image via Fastboot (see below), keeping `boot_stock.img` on hand for rollback.

---

## Partition Table Reference

From `/dev/block/by-name/` and `fastboot getvar all`:

| Partition | Block Device | Size | Type |
| --- | --- | --- | --- |
| `uboot` | `mmcblk2p1` | 4 MB (`0x400000`) | U-Boot |
| `trust` | `mmcblk2p2` | 4 MB (`0x400000`) | U-Boot |
| `misc` | `mmcblk2p3` | 4 MB (`0x400000`) | U-Boot |
| `resource` | `mmcblk2p4` | 16 MB (`0x1000000`) | U-Boot |
| `kernel` | `mmcblk2p5` | 32 MB (`0x2000000`) | U-Boot |
| `dtb` | `mmcblk2p6` | 4 MB (`0x400000`) | U-Boot |
| `dtbo` | `mmcblk2p7` | 4 MB (`0x400000`) | U-Boot |
| `vbmeta` | `mmcblk2p8` | 1 MB (`0x100000`) | U-Boot |
| `boot` | `mmcblk2p9` | 32 MB (`0x2000000`) | U-Boot |
| `recovery` | `mmcblk2p10` | 64 MB (`0x4000000`) | U-Boot |
| `backup` | `mmcblk2p11` | 112 MB (`0x7000000`) | U-Boot |
| `security` | `mmcblk2p12` | 4 MB (`0x400000`) | U-Boot |
| `cache` | `mmcblk2p13` | 512 MB (`0x20000000`) | ext4 |
| `system` | `mmcblk2p14` | 2.5 GB (`0xa0000000`) | ext4 |
| `metadata` | `mmcblk2p15` | 16 MB (`0x1000000`) | ext4 |
| `vendor` | `mmcblk2p16` | 512 MB (`0x20000000`) | ext4 |
| `oem` | `mmcblk2p17` | 512 MB (`0x20000000`) | ext4 |
| `frp` | `mmcblk2p18` | 512 KB (`0x80000`) | U-Boot |
| `userdata` | `mmcblk2p19` | ~10.2 GB (`0x290c7be00`) | U-Boot |

---

## Recovery & Fastboot Reference (Known Quirks)

### Entering Android Recovery
1. Power off completely (hold **Power** 10–15 seconds if needed).
2. Hold **Volume Up (+)** and press **Power** until the **Android Recovery** menu appears.
3. Navigate with **Volume Up / Down** and select with **Power**.

### Known Recovery Limitations
- **`Apply update from ADB` is broken over USB:** Even when the screen says *"Now send the package you want to apply to the device with `adb sideload <filename>`"*, the USB gadget stays stuck advertising MTP only (`2207:0001`, `bInterfaceSubClass=255, bInterfaceProtocol=0`) instead of switching to ADB (`bInterfaceSubClass=66, bInterfaceProtocol=1`). `adb` on the host cannot see it.
- **`Apply update from SD card` (TF card slot):**
  - The rear **TF card** slot takes a standard **microSD** card; partition 1 (FAT32) mounts at `/mnt/external_sd/`.
  - Rockchip's recovery hardcodes the path `/mnt/external_sd/update.zip` regardless of which `.zip` you highlight in the file browser.
  - Even though the build string says `test-keys`, recovery's `/res/keys` rejects zips signed with the standard public AOSP `testkey` (`SignApk -w` fails with `E:failed to verify whole-file signature` / `E:error: 21`).

### Entering & Exiting Fastboot Mode
- From Recovery, select **`Reboot to bootloader`** (or from ADB, run `adb reboot bootloader`).
- The screen appears **frozen on the boot logo** — this is normal. On the host PC, the device enumerates as `18d1:d00d` and responds to `fastboot devices` and `fastboot getvar all`.
- **Reboot loop quirk:** Running `fastboot reboot` reboots straight back into Fastboot (U-Boot does not clear `bootonce-bootloader` from `misc`). Use **`fastboot continue`** to resume normal Android boot:
  ```bash
  fastboot continue
  ```
