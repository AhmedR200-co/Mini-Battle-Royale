# Mini Battle Royale (C++ / OpenGL)

**التحكم:** W A S D للحركة، الماوس للنظر، Space للقفز، كليك شمال للضرب، R جولة جديدة، Esc خروج.

## 1) النسخة الأساسية (OpenGL + Windows فقط، ضد Bots)

من "x64 Native Tools Command Prompt" بتاع Visual Studio:

    cl /EHsc /O2 main.cpp opengl32.lib user32.lib gdi32.lib

أو بـ MinGW:

    g++ main.cpp -O2 -o main.exe -lopengl32 -lgdi32 -luser32

## 2) نسخة البونص (Steam متعدد اللاعبين)

1. نزّل Steamworks SDK من partner.steamgames.com وفك الضغط في فولدر `sdk` جنب الكود.
2. ابنِ بـ Visual Studio:

       cl /EHsc /O2 /DUSE_STEAM main.cpp /I sdk\public sdk\redistributable_bin\win64\steam_api64.lib opengl32.lib user32.lib gdi32.lib

3. انسخ `sdk\redistributable_bin\win64\steam_api64.dll` جنب `main.exe`.
4. اعمل ملف `steam_appid.txt` جنبه، مكتوب فيه `480`.
5. افتح Steam على جهازين بحسابين مختلفين وشغّل اللعبة على الأول، وبعد ثواني على التاني. التاني بيدخل غرفة الأول تلقائيًا.

صاحب الغرفة هو اللي يقدر يبدأ جولة جديدة بـ R.

## نقاط تشرحها في المناقشة

- **التحويلات والكاميرا:** `glFrustum` للمنظور، و`glRotatef`/`glTranslatef` لكاميرا الشخص الأول.
- **الإضاءة والخامات:** ضوء اتجاهي، و texture متولدة بالكود من غير ملفات صور.
- **تأثيرات:** ضباب، وشفافية (Blending) لدايرة الأمان.
- **HUD:** رسم 2D بـ `glOrtho`.
- **التصادم والضرب:** صناديق AABB و Ray casting.
- **الشبكة:** Steam Lobby مع P2P. كل لاعب بيبعت حالته 30 مرة في الثانية.
