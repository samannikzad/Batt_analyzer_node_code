# راهنمای راه‌اندازی clangd برای پروژه‌های STM32 (CubeIDE) داخل Cursor

این سند خلاصه‌ی تمام کارهایی است که انجام دادیم تا:
- **Go to Definition** کار کند
- **Auto-complete / Suggest** کار کند
- مسیرهای HAL/CMSIS و ماکروها درست شناخته شوند

این روش مخصوص پروژه‌های STM32 که با **STM32CubeIDE** تولید می‌شوند (ساختار `Core/`, `Drivers/` و معمولاً Build با `Debug/makefile`) است.

---

## 1) اکستنشن‌های لازم
- **clangd**: `llvm-vs-code-extensions.vscode-clangd`
- (اختیاری) **C/C++**: `ms-vscode.cpptools` فقط برای ابزارها/دیباگ؛ IntelliSense آن را غیرفعال می‌کنیم.

---

## 2) تنظیمات Workspace برای جلوگیری از تداخل (خیلی مهم)
فایل زیر را بساز/نگه دار:
- `.vscode/settings.json`

کارهایی که داخلش انجام دادیم:
- **خاموش کردن IntelliSense اکستنشن Microsoft** تا با clangd تداخل نکند:
  - `"C_Cpp.intelliSenseEngine": "disabled"`
- فعال کردن پیشنهادهای ادیتور (اگر پیشنهادها خاموش باشند، حتی با clangd سالم هم چیزی نمایش داده نمی‌شود):
  - `"editor.quickSuggestions"`, `"editor.suggestOnTriggerCharacters"`, …
- فعال کردن آپشن‌های مفید clangd:
  - `--background-index`
  - `--completion-style=detailed`
  - `--all-scopes-completion`
  - `--function-arg-placeholders`
  - `--enable-config`

### نکته بحرانی
قبلاً یک خط داشتیم:
- `"clangd.path": "clangd"`

ولی چون **`clangd` روی PATH ویندوز موجود نبود**، باعث می‌شد clangd بالا نیاید و در نتیجه
**Go to Definition** و **Auto-complete** خراب شوند.

پس این خط را **حذف کردیم** تا اکستنشن clangd از clangd داخلی/خودش استفاده کند.

---

## 3) معرفی Include Path و Defineها به clangd
برای اینکه clangd کتابخانه‌های پروژه STM32 را بشناسد، حداقل باید این‌ها را داشته باشد:
- Defines مثل:
  - `USE_HAL_DRIVER`
  - `STM32F103xB` (یا مدل MCU پروژه‌ی خودت)
- Include path ها مثل:
  - `Core/Inc`
  - `Drivers/STM32F1xx_HAL_Driver/Inc`
  - `Drivers/STM32F1xx_HAL_Driver/Inc/Legacy`
  - `Drivers/CMSIS/Device/ST/STM32F1xx/Include`
  - `Drivers/CMSIS/Include`

ما دو لایه گذاشتیم:

### 3.1) فایل `.clangd` (Fallback کانفیگ)
در ریشه پروژه:
- `.clangd`

که داخلش `CompileFlags: Add:` دارد و include/define/target را به clangd می‌دهد.

### 3.2) فایل `compile_flags.txt` (Fallback بسیار موثر برای Auto-complete)
در ریشه پروژه:
- `compile_flags.txt`

این فایل کمک می‌کند حتی وقتی `compile_commands.json` نداریم، clangd باز هم برای فایل‌های C پیشنهاد بدهد.
برای STM32 معمولاً این‌ها کافی‌اند:
- `--target=arm-none-eabi`
- `-D...`
- `-I...`

> تجربه‌ی ما در همین پروژه: بعد از اضافه شدن `compile_flags.txt`، **Auto-complete درست شد**.

---

## 4) (بهترین حالت) تولید compile_commands.json
بهترین و دقیق‌ترین حالت clangd وقتی است که `compile_commands.json` داشته باشی، چون دقیقاً فلگ‌های واقعی هر فایل را می‌فهمد.

ما این اسکریپت را اضافه کردیم:
- `tools/gen_compile_commands.ps1`

که با ابزار `compiledb` از روی `make` دیتابیس کامپایل می‌سازد:

```powershell
py -m pip install compiledb
.\tools\gen_compile_commands.ps1
```

### پیش‌نیاز
این پروژه `make` را داخل PATH نداشت، پس تولید `compile_commands.json` فعلاً با خطا می‌خورد.
هر وقت `make` را در PATH آوردی (یا از محیطی که make دارد اجرا کردی)، این مرحله را انجام بده.

---

## 5) Git ignore برای فایل‌های تولیدی
در `.gitignore` اضافه کردیم:
- `/compile_commands.json`
- `/.cache/`

تا خروجی‌های تولیدی و کش‌ها توی git commit نشوند.

---

## 6) چک‌لیست سریع وقتی مشکل برگشت
اگر دوباره Go to Definition یا Auto-complete مشکل داشت:

- **Reload Window**:
  - `Ctrl+Shift+P` → `Developer: Reload Window`
- **Restart clangd**:
  - `Ctrl+Shift+P` → `clangd: Restart language server`
- **تست forced suggest**:
  - `Ctrl+Space`
- **بررسی include/define**:
  - مطمئن شو `compile_flags.txt` یا `.clangd` برای MCU درست تنظیم شده (مثل `STM32F103xB`).

---

## 7) فایل‌هایی که در این پروژه اضافه/ویرایش شدند
اضافه شد:
- `.vscode/settings.json`
- `.clangd`
- `compile_flags.txt`
- `tools/gen_compile_commands.ps1`
- `CLANGD_STM32_CURSOR_SETUP.md` (همین فایل)

ویرایش شد:
- `.gitignore`

---

## 8) برای پروژه جدید چه چیزهایی را کپی کن؟
برای شروع یک پروژه STM32 جدید داخل Cursor، این‌ها را از این پروژه کپی کن:
- `.vscode/settings.json`
- `.clangd`
- `compile_flags.txt`
- (اختیاری) `tools/gen_compile_commands.ps1`
- و سپس در `.clangd` و `compile_flags.txt` فقط **مدل MCU** و **مسیرهای include** را با پروژه جدید تطبیق بده.

