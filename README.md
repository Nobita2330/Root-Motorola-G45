# Root-Motorola-G45 (Moto G45 5G fogos) — Kernel Rebuild (Wakacaw Base)

<p align="center">
  <img src="assets/nobi-logo.png" alt="NOBI Logo" width="200" />
</p>

🌐 **Bahasa Indonesia** | <a href="README.en.md"><strong>Bahasa Inggris</strong></a>

---

Repositori *rebuild* kernel berbasis **WakacawProject (`wkcw-dump`)** untuk **Motorola Moto G45 5G (`fogos`)** pada kernel **Linux `5.4.302`**. *Source code* hasil *rebuild* sudah disertakan di repositori ini agar bisa langsung dilihat, ditelusuri, dan dicek perubahannya.

> **Catatan:** Repositori ini merupakan hasil **rebuild** dan penyesuaian *source* dari **Byben (`@heybyben` / `@wkcwproject`)**, bukan pembuatan *base source* dari nol.

### Spesifikasi & Detail Dalaman Kernel
- **Base Source:** WakacawProject (`wkcw-dump`) — Linux `5.4.302`
- **Target Device:** Motorola Moto G45 5G (`fogos`)
- **Root & Hiding:** SukiSU Nova + SUSFS `v2.4.0` + `CONFIG_TMPFS_XATTR`
- **Jaringan & Daya:** TCP BBRv3 + FQ scheduler serta dukungan kontrol arus pengisian daya via `sysfs` (`/sys/class/power_supply/usb/input_current_limit`)
- **Akses Source & Riwayat Cek:** *Source code* berada langsung di repositori ini; perubahan detail dapat diperiksa melalui daftar folder/file atau riwayat **Commits** di GitHub.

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
