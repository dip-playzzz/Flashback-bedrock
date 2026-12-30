// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <jni.h>

namespace flashback::ui {
void frame(JavaVM* vm); // call once per frame
}
