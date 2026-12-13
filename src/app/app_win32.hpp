#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <objidl.h>
#include <commctrl.h>
#include <gdiplus.h>
#include <optional>
#include <filesystem>
#include <string>
#include "radial/core.hpp"
#include "radial/io.hpp"
#include "radial/editing.hpp"
#include "radial/visual.hpp"
#include "radial/viewport.hpp"

namespace gui {
std::wstring wide(const std::string& text);
std::string utf8(const std::wstring& text);
std::wstring format(double value,int decimals=3);
std::wstring powerText(radial::Complex power);
void paintScene(HDC dc, const radial::visual::Scene& scene, int width, int height,
                double zoom=1,double panX=0,double panY=0);
bool saveWindowBmp(HWND window,const std::filesystem::path& path);
std::optional<radial::Json> sourceDialog(HWND owner,const radial::Json& network);
std::optional<radial::Json> lineDialog(HWND owner,const radial::Json& network,int index=0);
std::optional<radial::Json> loadDialog(HWND owner,const radial::Json& network,int index=-1);
std::optional<radial::Json> bankDialog(HWND owner,const radial::Json& network,int index=-1);
std::optional<radial::Json> faultDialog(HWND owner,const radial::Json& network,int index=-1);
std::optional<radial::Suggestion> compensationDialog(HWND owner,const radial::Json& network);
extern bool automaticDialogAccept;
extern HFONT uiFont;
}
