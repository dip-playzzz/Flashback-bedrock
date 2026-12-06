# WindUIBE integration (optional)

flashback-bedrock can show its Recordings library through **WindUIBE**
(https://github.com/RealBatu20/WindUIBE, MIT, (c) 2026 RealBatu20), a separate LeviLauncher native mod that
draws a WebView overlay. WindUIBE is **not bundled and not linked**: flashback-bedrock looks its exported C
functions up at runtime with `dlsym(RTLD_DEFAULT, ...)` (see `src/replay/WindUiLibrary.cpp`). If the mod is
not installed, not ready, or a command fails, the built-in ImGui library is used instead.

The function names and the JSON command shapes used here follow WindUIBE's published
`include/WindUI.h` / `include/WindUI.hpp` (MIT). No WindUIBE source code is copied into this repository.

WindUIBE's own license (MIT):

    MIT License
    Copyright (c) 2026 RealBatu20

    Permission is hereby granted, free of charge, to any person obtaining a copy of this software and
    associated documentation files (the "Software"), to deal in the Software without restriction, including
    without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
    copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the
    following conditions: The above copyright notice and this permission notice shall be included in all
    copies or substantial portions of the Software. THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF
    ANY KIND, EXPRESS OR IMPLIED. (Full text: see WindUIBE's LICENSE.)

Force the built-in ImGui library: create `library-ui.txt` next to `editor-settings.txt` containing `imgui`.
