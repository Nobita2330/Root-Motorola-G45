# Root-Motorola-G45 (`fogos`) — Kernel Rebuild (Wakacaw Base)

<p align="center">
  <img src="assets/motorola-logo.png" alt="Motorola Logo" width="120" /><br/>
  <img src="assets/moto-g45-5g.png" alt="Motorola Moto G45 5G (fogos)" width="420" />
</p>

🌐 <a href="#id-top"><strong>Bahasa Indonesia</strong></a> | <a href="#en-section"><strong>Bahasa Inggris</strong></a>

---

<div id="id-top"></div>

Repositori *rebuild* kernel berbasis **WakacawProject (`wkcw-dump`)** untuk **Motorola Moto G45 5G (`fogos`)** pada kernel **Linux `5.4.302`**.

> **Catatan:** Repositori ini merupakan hasil **rebuild** dan penyesuaian *source* dari **Byben (`@heybyben` / `@wkcwproject`)**, bukan pembuatan *base source* dari nol.

### Spesifikasi & Detail Dalaman Kernel
- **Base Source:** WakacawProject (`wkcw-dump`) — Linux `5.4.302`
- **Referensi Dump Source:**
  - `https://gitlab.com/wkcw-dump/motorola/fogos/-/tree/user-15-V1UGS35H.75-14-9-3-1-6-b3ca59-release-keys/`
  - `https://gitlab.com/wkcw-dump/poco/onyx/-/tree/missi-user-17-CP2A.260605.016-17OS4.0.261119.233507133.QCPEGL.S-release-keys/`
- **Target Device:** Motorola G45 5G (`fogos`)
- **Root & Hiding:** SukiSU Nova + SUSFS `v2.4.0` + `CONFIG_TMPFS_XATTR`
- **Jaringan & Daya:** TCP BBRv3 + FQ scheduler serta dukungan kontrol arus pengisian daya via `sysfs` (`/sys/class/power_supply/usb/input_current_limit`)

### Status Pengujian & Rilis
- **ROM Teruji:** Sudah diuji pada rilis `https://t.me/EuthymiaUpdates/83` dan akan diuji juga di ROM lain sambil tetap mempertahankan base kernel `5.4`.
- **Rilis `.zip`:** Paket siap *flash* akan ditempatkan pada tab **Releases** setelah *build* teruji stabil.

### Credits
- **Byben (`@heybyben` / `@wkcwproject` — WakacawProject)** — Pembuat awal *source* / dump Wakacaw
- **SukiSU Nova & KernelSU Team** — Solusi *root* berbasis kernel
- **simonpunk (SUSFS)** — *Kernel-level root hiding* (`SUSFS v2.4.0`)
- **Google BBR Team** — TCP BBRv3
- **Rebuild & Maintainer:** `Nobita2330`

### ⚠️ Peringatan untuk yang Ingin Mencoba atau Membantu Menguji
- **Khusus Perangkat Cocok:** Hanya untuk **Motorola Moto G45 5G (`fogos`)**. Jangan mem-*flash* ke perangkat lain karena berisiko *bootloop* atau *hardbrick*.
- **Masih Tahap Uji Coba (*WIP*):** *Build* masih dalam proses *rebuild* dan pengujian lintas ROM. *Bug*, *reboot* acak, atau perbedaan perilaku *driver* bisa saja terjadi.
- **Wajib Backup Penuh:** Selalu *backup* partisi penting (`boot`, `dtbo`, `vendor_boot`, dan data penting) sebelum mencoba *flashing* atau melakukan *testing*.
- **Risiko Ditanggung Sendiri (*DWYOR*):** Segala risiko kerusakan perangkat, kehilangan data, atau masalah sistem akibat percobaan/pengujian berada di luar tanggung jawab *maintainer* maupun pembuat *base source*.
- **Jika Ingin Membantu Uji Coba / Kontribusi:** Sertakan log/catatan yang jelas (versi *commit*/*build*, ROM yang dipakai untuk tes, langkah reproduksi, dan *logcat*/*dmesg* jika ada *issue*) agar mudah ditelusuri.

---

<div id="en-section"></div>

<details open>
<summary><strong>🌐 Bahasa Inggris / English</strong></summary>

A custom kernel **rebuild** repository based on **WakacawProject (`wkcw-dump`)** for **Motorola Moto G45 5G (`fogos`)** on **Linux `5.4.302`**.

> **Note:** This repository is a **rebuild** and customization of the original source created by **Byben (`@heybyben` / `@wkcwproject`)**, not built from scratch.

### Kernel Specifications & Features
- **Base Source:** WakacawProject (`wkcw-dump`) — Linux `5.4.302`
- **Reference Dump Sources:**
  - `https://gitlab.com/wkcw-dump/motorola/fogos/-/tree/user-15-V1UGS35H.75-14-9-3-1-6-b3ca59-release-keys/`
  - `https://gitlab.com/wkcw-dump/poco/onyx/-/tree/missi-user-17-CP2A.260605.016-17OS4.0.261119.233507133.QCPEGL.S-release-keys/`
- **Target Device:** Motorola G45 5G (`fogos`)
- **Root & Hiding:** SukiSU Nova + SUSFS `v2.4.0` + `CONFIG_TMPFS_XATTR`
- **Network & Power:** TCP BBRv3 + FQ packet scheduler and charging current control support via `sysfs` (`/sys/class/power_supply/usb/input_current_limit`)

### Testing Status & Releases
- **Tested ROM:** Tested against `https://t.me/EuthymiaUpdates/83` with further testing planned across other ROMs while staying on the `5.4` kernel base.
- **Flashable `.zip` Releases:** Ready-to-flash packages will be uploaded to the **Releases** tab once testing is complete.

### Credits
- **Byben (`@heybyben` / `@wkcwproject` — WakacawProject)** — Original creator of the Wakacaw kernel source / dump
- **SukiSU Nova & KernelSU Team** — Kernel-based root solution
- **simonpunk (SUSFS)** — Kernel-level root hiding (`SUSFS v2.4.0`)
- **Google BBR Team** — TCP BBRv3 congestion control
- **Rebuild & Maintainer:** `Nobita2330`

### ⚠️ Warning for Anyone Trying or Helping to Test
- **Device-Specific Only:** Intended solely for **Motorola Moto G45 5G (`fogos`)**. Do not flash on other devices to avoid *bootloop* or *hardbrick*.
- **Work in Progress (*WIP*):** Builds are still undergoing rebuilds and cross-ROM testing. Bugs, unexpected reboots, or driver quirks may occur.
- **Back Up First:** Always back up critical partitions (`boot`, `dtbo`, `vendor_boot`, and important user data) before flashing or testing.
- **Do With Your Own Risk (*DWYOR*):** Neither the maintainer nor the upstream source creator is responsible for bricked devices, data loss, or system issues resulting from testing or usage.
- **If You Want to Help Test / Contribute:** Provide clear details (build/commit info, ROM tested, reproduction steps, and `dmesg`/`logcat` logs when reporting issues) so problems can be diagnosed accurately.

</details>
