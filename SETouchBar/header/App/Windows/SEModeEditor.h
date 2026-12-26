// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <functional>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <windows.h>

#include <Bar/SEBarScreen.h>
#include <Layers/SELayer.h>
#include <Modes/SEJson.h>
#include <Modes/SEModeLibrary.h>
#include <Music/SEMusicAnalyzer.h>

/// The Customize window: changes the font, icon and layers of a mode, shown live
/// in its preview and on the bar. In parts: SEModeEditor.cpp is the window itself,
/// the others the document, the layers and the icon.
class SEModeEditor
{
public:
	/// Opens the editor and waits until it is closed.
	static void Edit( HWND _Owner, SEModeLibrary* _pModes, SEMusicAnalyzer* _pMusic, const std::string& _Id );

	/// Opens the mode's file in Notepad.
	static void EditFile( HWND _Owner, const SEModeLibrary* _pModes, const std::string& _Id );

private:
	static constexpr int PreviewWidth = 1085, PreviewHeight = 60; // of the bar's pixels

	SEModeEditor( HWND _Owner, SEModeLibrary* _pModes, SEMusicAnalyzer* _pMusic );
	~SEModeEditor();

	void Run();

	struct SESettingRow
	{
		const SELayerField* m_pField;
		HWND m_Label = nullptr, m_Slider = nullptr, m_Number = nullptr;
		std::vector<HWND> m_Swatches;
		std::vector<std::string> m_Colors;
	};

	static LRESULT CALLBACK Procedure( HWND _Window, UINT _uiMessage, WPARAM _W, LPARAM _L );

	LRESULT Handle( UINT _uiMessage, WPARAM _W, LPARAM _L );

	static int GetX( LPARAM _L ) { return static_cast<short>( LOWORD( _L ) ); }

	static int GetY( LPARAM _L ) { return static_cast<short>( HIWORD( _L ) ); }

	int Scaled( int _iSize ) const { return MulDiv( _iSize, m_iDpi, 96 ); }

	RECT ScaledArea( const RECT& _R ) const { return { Scaled( _R.left ), Scaled( _R.top ), Scaled( _R.right ), Scaled( _R.bottom ) }; }

	HWND Control( const wchar_t* _wszType, const std::wstring& _Text, DWORD _dwStyle, int _iId, int _iX, int _iY, int _iW, int _iH, bool _bBold );

	HWND Label( const std::wstring& _Text, int _iX, int _iY, int _iW, int _iH, bool _bBold );

	HWND Button( const std::wstring& _Text, int _iId, int _iX, int _iY, int _iW );

	void Create();

	/// The mode as a whole

	void Open( const std::string& _Id );

	void Fill();

	void FillFont();

	/// Shows m_Doc in the preview and on the bar.
	void Apply();

	bool IsUnsaved() const { return m_Doc.Dump() != m_Saved; }

	void Say( const std::wstring& _Text, bool _bError );

	/// Makes a change that Undo can take back. Changes in a row of the same
	/// kind, such as while dragging a slider, are taken back together.
	void Change( int _iKind, const std::function<void()>& _Make );

	bool MayLeave();

	bool Save();

	void SaveAsNew();

	void Reset();

	void ChooseModeFont();

	/// Layers

	std::vector<SEJson>* LayersOf( int _iGroup );

	SEJson* Layer();

	static std::string TextIn( const SEJson& _Json, const char* _szName );

	void FillLayers();

	/// The settings of the chosen layer.
	void ShowLayer();

	void DrawSwatch( const DRAWITEMSTRUCT& _Item );

	int PopUp( HMENU _Menu, HWND _Under );

	bool ChooseLayerColor( std::string& _Color );

	void SwatchPressed( int _iRowIndex, int _iAt );

	void SetNumber( int _iRowIndex, int _iNumber, bool _bFromSlider );

	void Slid( HWND _Slider );

	void AddLayer();

	void Arrange( int _iId );

	/// The icon

	/// Its colors, in order, as letter and color. The first swatch is "clear".
	std::vector<std::pair<std::string, std::string>> Palette() const;

	RECT SwatchArea( int _iI ) const;

	void PaintIcon( HDC _Dc );

	/// Makes sure the icon can be painted on: every row whole, only known letters.
	void PrepareIcon();

	void PaintCell( int _iMouseX, int _iMouseY );

	void Pressed( int _iX, int _iY, bool _bRight );

	void PaintPreview( HDC _Dc );

	void Command( int _iId, int _iNotice );

	static void MakeFolder( const SEModeLibrary* _pModes );

	static constexpr int StrokeChange = 1000000; // then the number of the brush stroke

	const HWND m_Owner;
	SEModeLibrary* m_pModes;
	SEMusicAnalyzer* m_pMusic;
	std::string m_Id, m_Saved;
	bool m_bBuiltIn = false;
	SEJson m_Doc;
	std::vector<SEJson> m_History;
	int m_iLastChange = 0;
	int m_iGroup = 1, m_iIndex = 0;            // the chosen layer; index -1 is the group's title
	std::vector<std::pair<int, int>> m_Places; // the same for each line of the list
	std::vector<SESettingRow> m_Rows;
	std::shared_ptr<const SEModeStyle> m_Style;
	SEBarScreen m_Preview{ PreviewWidth, PreviewHeight };
	std::set<int> m_Held;
	int m_iColor = 0, m_iStroke = 0; // of the icon
	bool m_bPainting = false, m_bFilling = false, m_bIsError = false;
	int m_iDpi = 96;
	HFONT m_Font = nullptr, m_Bold = nullptr;
	HWND m_Window = nullptr, m_Name = nullptr, m_FontButton = nullptr, m_TitleCase = nullptr, m_Margin = nullptr, m_Layers = nullptr,
	     m_Undo = nullptr, m_Heading = nullptr, m_Help = nullptr, m_Message = nullptr, m_Reset = nullptr, m_When = nullptr, m_WhenLabel = nullptr;
};
