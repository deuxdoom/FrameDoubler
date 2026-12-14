#pragma once
#include <windows.h>
#include <string>
namespace framedoubler::virtualcam {
HRESULT registerModule(const wchar_t* absoluteDllPath);
HRESULT unregisterModule();
std::wstring registeredModule();
bool registeredDeviceEntry(HKEY root = HKEY_CURRENT_USER);
}
