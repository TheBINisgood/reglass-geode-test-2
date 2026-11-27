# ReGlass (Geometry Dash / Geode)

Port của mod Minecraft **ReGlass** (RedxAx, MIT) sang **Geode** cho **Geometry Dash 2.2091 (Windows)**.

<img src="logo.png" width="150" alt="logo" />

## Yêu cầu
- Geode SDK **v6.0.0** (bản hỗ trợ GD 2.2091) và Geode CLI >= 4.0.0
- Biến môi trường `GEODE_SDK` trỏ tới SDK
- Visual Studio / clang-cl (toolchain mặc định của Geode trên Windows)

## Build
```sh
geode build
```
File `.geode` nằm trong thư mục `build/`. Chép vào `Geometry Dash/geode/mods/` hoặc dùng `geode package install`.

## Cấu trúc
| File | Vai trò |
|---|---|
| `mod.json` | Thông tin mod + toàn bộ **settings** (41 mục, hiện trong trang cài đặt của mod) |
| `src/Config.*` | Đọc settings (mỗi frame một lần) |
| `src/GlassNode.*` | Widget kính + shader liquid glass (blur, khúc xạ, tán sắc, fresnel, glare, bóng, hover/press) |
| `src/Styler.*` | Quét UI của GD mỗi frame, biến **mọi `CCScale9Sprite`** (nút, popup, panel, ô nhập, tab...), slider và dock thành kính |
| `src/main.cpp` | Hook duy nhất: `CCScheduler::update` |

## Tương ứng với ReGlass gốc
| ReGlass (Minecraft) | Bản GD |
|---|---|
| Buttons | Nút chữ (`ButtonSprite`) |
| Sliders | Slider (track + thumb) |
| Hotbar | Dock kính sau thanh nút dưới của menu chính |
| Containers | Popup / container (`FLAlertLayer`, mod popup...) |
| Container Text Panels | Panel con bên trong popup |
| Cancel Screen Darkening | Bỏ lớp tối phía sau popup |
| Tint / Blur / Shadow / Refraction / Fresnel / Glare / Hover / Press / Pixelated Grid | Giữ nguyên trong settings |

Không port: `Smoothing`, `Default Layer`, `Debug Step` (phụ thuộc kiến trúc render của Minecraft),
phím tắt và màn hình Playground (chỉnh trực tiếp trong settings của mod là xem được ngay).

## v1.1.0
- Mod giờ phủ **toàn bộ UI dùng 9-slice** (đúng các texture `GJ_square0x`, `square01_001`, `GJ_button_0x` mà texture pack thay), bật/tắt bằng setting **All UI**.
- Kính là *con* của 9-slice và ẩn các slice của nó mỗi frame -> nút/tab không còn quay lại texture mặc định khi bấm hoặc đổi trạng thái.
- Chưa phủ: nền `CCLayerColor` (ô list/cell), sprite tròn từ spritesheet, checkbox.
