# Catatan diskusi: port Fumes ke D4 (per 31/12/2026)

## Tujuan
- Port mod PC Fumes 1.0.4 (.NET, lisensi MIT) ke D4 Horizon RC132, Android ARM64, semirip mungkin dengan asli.
- Build lewat GitHub Actions.
- Setiap poin diskusi dicatat di file .md agar bisa dilanjutkan di akun lain.

## File awal
- Fumes.zip: hasil build lama (.so 14 KB, versi dasar)
- b3da10-Fumes-1_0_4.zip: mod asli
- D4-Port-Kit-RC132__4_.zip: port kit

## Sudah dikerjakan
- Fumes-D4-source.zip: Fumes.cpp ditulis ulang + workflow build.
- Lolos compile di komputer dan simulasi game tiruan. BELUM compile NDK, BELUM dites di HP.
- Fitur: bensin per mobil, meteran, nozzle + selang, harga/grade, jeriken, tumpahan, bahaya tembakan, blip/rute, menu ID/EN.
- Belum ada: ikon asli, siphon, lalu lintas isi bensin, tangki bocor, mobil ditinggal menyala, belajar SPBU, tali fisik, 7 bahasa, editor nozzle.

## Posisi sekarang
- User sudah ekstrak zip di HP, sedang upload ke GitHub.
- Upload semua file ke halaman utama repo, termasuk .github/workflows/build.yml.

## Berikutnya
1. Actions > Build Fumes, unduh artifact Fumes.
2. Impor Fumes.so, matikan plugin lama, restart game.
3. Laporkan error build pertama, atau jika muncul "Mode sederhana".

## Untuk akun lain
Lampirkan file ini, ketiga file awal, dan Fumes-D4-source.zip.
