#pragma once
#include "Common.h"
#include "Window.h"
#include "InputFrame.h"

namespace tee {
void EditLine(NativeWindow window,const InputFrame &frame,std::string &text);
}
