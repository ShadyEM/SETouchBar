// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <string>
#include <vector>

#include <windows.h>

#include <Layers/SELayer.h>
#include <Modes/SEJson.h>

/// Sizes, control numbers and color helpers the parts of the editor share.
namespace SEModeEditorTools
{
constexpr wchar_t SETOUCHBAR_EDITOR_CLASS[] = L"SETouchBarEditor";
constexpr int SETOUCHBAR_WIDTH = 920, SETOUCHBAR_HEIGHT = 640; // of the window, before scaling
constexpr RECT SETOUCHBAR_PREVIEW_AREA{ 16, 12, 904, 61 };
constexpr int SETOUCHBAR_CELL = 12, SETOUCHBAR_ICON_LEFT = 16, SETOUCHBAR_ICON_TOP = 294; // the icon's grid
constexpr int SETOUCHBAR_PALETTE_TOP = 492, SETOUCHBAR_SWATCH = 22, SETOUCHBAR_PER_ROW = 9;
constexpr int SETOUCHBAR_ROWS_TOP = 142, SETOUCHBAR_ROW_HEIGHT = 34, SETOUCHBAR_RIGHT = 508; // the settings of a layer
constexpr UINT SETOUCHBAR_REBUILD = WM_APP + 1;
constexpr std::size_t SETOUCHBAR_MOST_UNDO = 200;

constexpr const char* SETOUCHBAR_GROUPS[] = { "background", "keys", "front" };
constexpr const wchar_t* SETOUCHBAR_GROUP_TITLES[] = { L"BEHIND THE KEYS", L"EACH KEY", L"IN FRONT OF THE KEYS" };

enum eSEControlId
{
	SETOUCHBAR_NAME = 100,
	SETOUCHBAR_FONT,
	SETOUCHBAR_TITLE_CASE,
	SETOUCHBAR_MARGIN,
	SETOUCHBAR_LAYERS,
	SETOUCHBAR_ADD,
	SETOUCHBAR_REMOVE,
	SETOUCHBAR_UP,
	SETOUCHBAR_DOWN,
	SETOUCHBAR_COPY,
	SETOUCHBAR_UNDO,
	SETOUCHBAR_SAVE,
	SETOUCHBAR_SAVE_NEW,
	SETOUCHBAR_RESET,
	SETOUCHBAR_TEXT,
	SETOUCHBAR_FOLDER,
	SETOUCHBAR_WHEN,
	SETOUCHBAR_MESSAGE,
	SETOUCHBAR_FIRST_ROW = 1000 // then 100 for each setting: 0 slider, 1 number, 10 and up colors
};

std::vector<std::string> WordsOf( const std::string& _Text );
std::vector<std::string> ColorsOf( const SEJson& _Layer, const SELayerField& _Field );
COLORREF ToColorRef( const std::string& _Text );
std::string FromColorRef( COLORREF _Color );
} // namespace SEModeEditorTools
