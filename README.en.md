# Root-Motorola-G45 (Moto G45 5G fogos) — Kernel Rebuild (Wakacaw Base)

<p align="center">
  <img src="assets/nobi-logo.png" alt="NOBI Logo" width="200" />
</p>

🌐 <a href="README.md"><strong>Bahasa Indonesia</strong></a> | **Bahasa Inggris**

---

A custom kernel **rebuild** repository based on **WakacawProject (`wkcw-dump`)** for **Motorola Moto G45 5G (`fogos`)** on **Linux `5.4.302`**. Core details are shown upfront, with expandable sections and direct links below for anyone who wants to inspect everything in full.

> **Note:** This repository is a **rebuild** and customization of the original source created by **Byben ([`@heybyben`](https://t.me/heybyben) / [`@wkcwproject`](https://t.me/wkcwproject))**, not built from scratch.

### Quick Overview
- **Base Source:** WakacawProject (`wkcw-dump`) — Linux `5.4.302`
- **Target Device:** Motorola Moto G45 5G (`fogos`)
- **Core Features:** SukiSU Nova + SUSFS `v2.4.0` + TCP BBRv3
- **Releases:** Tested against [**`EuthymiaUpdates/83`**](https://t.me/EuthymiaUpdates/83) and runs cleanly without issues; flashable `.zip` packages are available in the **Releases** tab.

<details>
<summary><strong>🔽 Click to View Full Kernel Internals</strong></summary>

- **Base Source:** WakacawProject (`wkcw-dump`) — Linux `5.4.302`
- **Target Device:** Motorola Moto G45 5G (`fogos`)
- **Root & Hiding:** SukiSU Nova + SUSFS `v2.4.0` + `CONFIG_TMPFS_XATTR`
- **Network & Power:** TCP BBRv3 + FQ packet scheduler and charging current control support via `sysfs` (`/sys/class/power_supply/usb/input_current_limit`)
- **Full Source Access:** Open the [**`kernel/`**](kernel) directory to browse the complete kernel source tree, or check the **Commits** history on GitHub.

</details>

<p>
  <a href="kernel"><strong>📂 Browse Full Kernel Source (kernel/)</strong></a> •
  <a href="../../commits/main"><strong>🕒 View Commits History</strong></a>
</p>

### Credits
- **Byben ([`@heybyben`](https://t.me/heybyben) / [`@wkcwproject`](https://t.me/wkcwproject) — WakacawProject)** — Original creator of the Wakacaw kernel source / dump
- **SukiSU Nova & KernelSU Team** — Kernel-based root solution
- **simonpunk (SUSFS)** — Kernel-level root hiding (`SUSFS v2.4.0`)
- **Google BBR Team** — TCP BBRv3 congestion control
- **Rebuild & Maintainer:** `Nobita2330`

### ⚠️ Warning for Anyone Trying or Using
- **Device-Specific Only:** Intended solely for **Motorola Moto G45 5G (`fogos`)**. Do not flash on other devices to avoid *bootloop* or *hardbrick*.
- **Back Up First:** Always back up critical partitions (`boot`, `dtbo`, `vendor_boot`, and important user data) before flashing.
- **Do With Your Own Risk (*DWYOR*):** Neither the maintainer nor the upstream source creator is responsible for bricked devices, data loss, or system issues resulting from usage.
- **Issue Reports & Contributions:** When reporting issues, include build/release info, ROM used, reproduction steps, and `dmesg`/`logcat` logs so problems can be diagnosed accurately.
