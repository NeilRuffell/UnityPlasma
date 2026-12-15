# Xenial appearance inventory — successful third attempt

Archive unityplasma-xenial-reference-UDeHYAww.zip, 674601 bytes, 54 entries, CRC clean, SHA256 f1ce53edaf71ffc2ad6386cfba00a54d36574954150bae787be2a92d66716a08. Revision af6bf0301ff40d204a1b99dbbd2b4ec2217f1910. Untracked tools/__pycache__/ only; no tracked changes reported. Outer exit 0. Seven policy tests passed. Both signed suites accepted pinned 2012 RSA fingerprint 790BC7277767219C42C86F933B4FE6ACC0B21F32 with GPGv exit 2 from the known missing legacy DSA key. Xenial and xenial-updates main/amd64 compressed indices passed signed SHA256/size checks per host script. All ten requested packages verified and extracted, missing lists empty. Included metadata bytes matched their payload manifest entries on archive review; binary packages and index bytes remain on the host, not in ZIP. No PNG captures expected. This is successful host acquisition evidence, not an independent rerun of GPGv or the binary package hashes by the reviewer.

| Package | Version | SHA256 |
|---|---|---|
| adwaita-icon-theme | 3.18.0-2ubuntu3.1 | 2462e7f0fa6a1c82a43931db4f2017d666f78ffbb61bf3aea1e79ad0bce9287e |
| humanity-icon-theme | 0.6.10.1 | a4a128eb0ec76ceef8758accfa4eee1bcc9c9c7aa408477c0b3bb396a356c186 |
| light-themes | 14.04+16.04.20180326-0ubuntu1 | 8c951f6d19129995a7226c36185015fa428797a73acce559ac62559e0e0b04bd |
| ttf-ubuntu-font-family | 1:0.83-0ubuntu2 | 7c7b722bc96a709badcd28ed54e14d4bcea601c3d6951a20f3b3e81c2b41a24c |
| ubuntu-artwork | 1:14.04+16.04.20180326-0ubuntu1 | b91364e97e1466102d24470f2909956618aeed7512b3fb0b07e01ee2a9b52061 |
| ubuntu-mono | 14.04+16.04.20180326-0ubuntu1 | 7f17f5df9f36e8a3c55fd6bfa52135d23e93b051ad19ae10f2de10e4c3169f80 |
| ubuntu-settings | 15.10.8 | cbb05b3b537f053e9b421dcff6c3bb3b8bd6e3ba82eee865c8567db90fef03df |
| ubuntu-wallpapers | 16.04.1-0ubuntu1 | a5ef223ac312059c807a3e4be291ef248ae749781269dba42b5bbf5333146b45 |
| ubuntu-wallpapers-xenial | 16.04.1-0ubuntu1 | ebebc25dc610f5ce599e6a7e54bc19de88d7ca1e6b8ea8675a4602fce8d497d2 |
| unity-asset-pool | 0.8.24+15.04.20141217-0ubuntu2 | 15c5b15884240e011fbeb43e7aa57829d7bc00463b5c44f7b1e975a0c3e24163 |

Original ubuntu-settings override confirms Ambiance, ubuntu-mono-dark, DMZ-White, Ubuntu 11, Ubuntu Mono 13, Ubuntu Bold 11 title, left close/minimize/maximize and warty-final-ubuntu.png. Ubuntu wallpaper XML explicitly specifies zoom; original PNG SHA256 1bb17dfa4b0e9dfedc8726334c922c26339201e1d09e00b141ae9d39ea80e261, license CC-BY-SA-3.0 per included copyright. The 2018 light-themes package differs from the earlier pinned 2016 one; do not silently change the existing panel reference. These are signed archive selections, not proven original VM installed versions. The updates metadata is dated 15 December 2026, not a 2019 snapshot. Actual VM settings and matched screenshots remain outstanding.

## First isolated appearance candidate

Run bash preview.sh --xenial-wallpaper. Stage only the original pinned wallpaper in a fresh private directory, retaining original copyright and original PNG in the evidence ZIP. Reuse prior local deb only if hash and size match; otherwise download the exact pinned package. Check package identity and extracted image/copyright hashes. Apply via stock Plasma scripting API on the verified private bus, with org.kde.image, Image and FillMode 2 (PreserveAspectCrop), no blur. Readback marker and full desktop capture are separate evidence; check visible screenshot regions against original asset after upload. This is an isolated source-derived wallpaper candidate, not a matched Unity VM comparison. Do not change fonts, icons, launcher tint, panel code or decorations in this iteration. Standard preview remains unchanged without the option. API inspected at KDE plasma-workspace v6.7.5: shell/scripting/applet.cpp, containment.cpp and wallpapers/image/imagepackage/contents/config/main.xml and ui/main.qml. Host rendering untested; no main merge or installation.
