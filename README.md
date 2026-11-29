# Root-Motorola-G45 (Moto G45 5G fogos) — Kernel Rebuild (Wakacaw Base)

<p align="center">
  <img src="assets/nobi-logo.png" alt="NOBI Logo" width="200" />
</p>

🌐 **Bahasa Indonesia** | <a href="README.en.md"><strong>Bahasa Inggris</strong></a>

---

Repositori *rebuild* kernel berbasis **WakacawProject (`wkcw-dump`)** untuk **Motorola Moto G45 5G (`fogos`)** pada kernel **Linux `5.4.302`**. Ringkasan utama ditampilkan di depan, dan Anda bisa membuka rincian lengkap atau menelusuri *source* menyeluruh lewat tombol/tautan di bawah.

> **Catatan:** Repositori ini merupakan hasil **rebuild** dan penyesuaian *source* dari **Byben ([`@heybyben`](https://t.me/heybyben) / [`@wkcwproject`](https://t.me/wkcwproject))**, bukan pembuatan *base source* dari nol.

### Ringkasan Utama
- **Base Source:** WakacawProject (`wkcw-dump`) — Linux `5.4.302`
- **Target Device:** Motorola Moto G45 5G (`fogos`)
- **Fitur Utama:** SukiSU Nova + SUSFS `v2.4.0` + TCP BBRv3
- **Rilis:** Sudah diuji pada rilis [**`EuthymiaUpdates/83`**](https://t.me/EuthymiaUpdates/83) dan berjalan lancar tanpa masalah; paket `.zip` tersedia pada tab **Releases**.

<details>
<summary><strong>🔽 Klik untuk Lihat Rincian Dalaman Kernel Menyeluruh</strong></summary>

- **Base Source:** WakacawProject (`wkcw-dump`) — Linux `5.4.302`
- **Target Device:** Motorola Moto G45 5G (`fogos`)
- **Root & Hiding:** SukiSU Nova + SUSFS `v2.4.0` + `CONFIG_TMPFS_XATTR`
- **Jaringan & Daya:** TCP BBRv3 + FQ scheduler serta dukungan kontrol arus pengisian daya via `sysfs` (`/sys/class/power_supply/usb/input_current_limit`)
- **Akses Source Menyeluruh:** Buka direktori [**`kernel/`**](kernel) untuk melihat seluruh *source tree* kernel, atau buka tab **Commits** untuk menelusuri riwayat perubahan per *commit*.

</details>

<p>
  <a href="kernel"><strong>📂 Lihat Source Kernel Menyeluruh (kernel/)</strong></a> •
  <a href="../../commits/main"><strong>🕒 Lihat Riwayat Commits</strong></a>
</p>

### Credits
- **Byben ([`@heybyben`](https://t.me/heybyben) / [`@wkcwproject`](https://t.me/wkcwproject) — WakacawProject)** — Pembuat awal *source* / dump Wakacaw
- **SukiSU Nova & KernelSU Team** — Solusi *root* berbasis kernel
- **simonpunk (SUSFS)** — *Kernel-level root hiding* (`SUSFS v2.4.0`)
- **Google BBR Team** — TCP BBRv3
- **Rebuild & Maintainer:** `Nobita2330`

### ⚠️ Peringatan untuk yang Ingin Mencoba atau Menggunakan
- **Khusus Perangkat Cocok:** Hanya untuk **Motorola Moto G45 5G (`fogos`)**. Jangan mem-*flash* ke perangkat lain karena berisiko *bootloop* atau *hardbrick*.
- **Wajib Backup Penuh:** Selalu *backup* partisi penting (`boot`, `dtbo`, `vendor_boot`, dan data penting) sebelum melakukan *flashing*.
- **Risiko Ditanggung Sendiri (*DWYOR*):** Segala risiko kerusakan perangkat, kehilangan data, atau masalah sistem akibat penggunaan berada di luar tanggung jawab *maintainer* maupun pembuat *base source*.
- **Laporan Masalah / Kontribusi:** Jika menemukan kendala, sertakan info *build*/rilis, ROM yang dipakai, langkah reproduksi, dan log `dmesg`/`logcat` agar mudah ditelusuri.
