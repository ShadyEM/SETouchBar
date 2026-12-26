// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <algorithm>
#include <cstdlib>

#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>

#include <App/Windows/SEModeEditor.h>
#include <App/Windows/SEModeEditorTools.h>
#include <App/Windows/SEWindowsHelpers.h>
#include <Layers/SELayerTypes.h>
#include <Text/Windows/SEUnicode.h>

using namespace SEModeEditorTools;
using namespace SEUnicode;
using namespace SEWindowsHelpers;

void SEModeEditor::Open( const std::string& _Id )
{
	const SEModeEntry entry = m_pModes->Find( _Id );
	m_Id = _Id;
	m_bBuiltIn = entry.m_bBuiltIn;
	m_Doc = entry.m_Json;
	m_Saved = m_Doc.Dump();
	m_History.clear();
	m_iLastChange = 0;
	m_iGroup = 1;
	m_iIndex = 0;
	m_iColor = 0;
}

void SEModeEditor::Fill()
{
	// everything, from doc_
	m_bFilling = true;
	const auto textOf = [&]( const char* _szName )
	{
		const SEJson* value = m_Doc.Find( _szName );
		return value ? value->m_Text : std::string();
	};
	SetWindowTextW( m_Name, Wide( textOf( "name" ) ).c_str() );
	const SEJson* titleCase = m_Doc.Find( "titleCase" );
	SendMessageW( m_TitleCase, BM_SETCHECK, titleCase && titleCase->m_dNumber != 0, 0 );
	const SEJson* margin = m_Doc.Find( "margin" );
	SendMessageW( m_Margin, TBM_SETPOS, TRUE, margin ? static_cast<LPARAM>( margin->m_dNumber ) : 48 );
	SetWindowTextW( m_Reset, m_bBuiltIn ? L"Reset to original" : L"Delete this mode" );
	m_bFilling = false;
	FillFont();
	FillLayers();
	ShowLayer();
	Apply();
}

void SEModeEditor::FillFont()
{
	const SEJson* font = m_Doc.Find( "font" );
	const SEJson* face = font ? font->Find( "face" ) : nullptr;
	std::string text = "Pixel letters";
	if ( face && !face->m_Text.empty() && face->m_Text != "pixel" )
	{
		const SEJson *height = font->Find( "height" ), *bold = font->Find( "bold" );
		text = face->m_Text + ", " + std::to_string( height ? static_cast<int>( height->m_dNumber ) : 32 ) +
		       ( bold && bold->m_dNumber != 0 ? ", bold" : "" );
	}
	SetWindowTextW( m_FontButton, Wide( text ).c_str() );
}

void SEModeEditor::Apply()
{
	try
	{
		const auto style = SEModeStyle::Read( m_Doc );
		m_pModes->SetDraft( style );
		m_Preview.SetMode( style, false, 0 );
		m_Preview.SetFaces( SampleFaces(), 1, 0, false );
		m_Style = style;
		Say( L"", false );
	}
	catch ( const std::exception& error )
	{
		Say( L"This cannot be shown: " + Wide( error.what() ), true );
	}
	const bool unsaved = IsUnsaved();
	const SEJson* name = m_Doc.Find( "name" );
	SetWindowTextW( m_Window, ( Wide( name ? name->m_Text : "" ) + ( unsaved ? L" (not saved)" : L"" ) + L" - Customize" ).c_str() );
	EnableWindow( m_Undo, !m_History.empty() );
	const RECT icon = ScaledArea( RECT{ SETOUCHBAR_ICON_LEFT - 2, SETOUCHBAR_ICON_TOP - 2, 250, 560 } );
	InvalidateRect( m_Window, &icon, TRUE );
}

void SEModeEditor::Say( const std::wstring& _Text, bool _bError )
{
	m_bIsError = _bError;
	SetWindowTextW( m_Message, _Text.c_str() );
	InvalidateRect( m_Message, nullptr, TRUE );
}

void SEModeEditor::Change( int _iKind, const std::function<void()>& _Make )
{
	if ( _iKind == 0 || _iKind != m_iLastChange || m_History.empty() )
	{
		m_History.push_back( m_Doc );
		if ( m_History.size() > SETOUCHBAR_MOST_UNDO )
		{
			m_History.erase( m_History.begin() );
		}
	}
	m_iLastChange = _iKind;
	_Make();
	Apply();
}

bool SEModeEditor::MayLeave()
{
	if ( !IsUnsaved() )
	{
		return true;
	}
	const int answer = MessageBoxW( m_Window, L"Save your changes to this mode?", L"Customize", MB_YESNOCANCEL | MB_ICONQUESTION );
	return answer == IDNO || ( answer == IDYES && Save() );
}

bool SEModeEditor::Save()
{
	try
	{
		SEModeStyle::Read( m_Doc );
	}
	catch ( const std::exception& )
	{
		Apply(); // says what is wrong
		return false;
	}
	if ( !m_pModes->Save( m_Id, m_Doc ) )
	{
		Say( L"The mode could not be saved in " + m_pModes->Folder().wstring(), true );
		return false;
	}
	m_Saved = m_Doc.Dump();
	Apply();
	Say( L"Saved.", false );
	return true;
}

void SEModeEditor::SaveAsNew()
{
	SEJson copy = m_Doc;
	const SEJson* name = copy.Find( "name" );
	std::string wanted = name ? name->m_Text : "";
	for ( const SEModeEntry& entry : m_pModes->List() )
	{
		if ( entry.m_Style && entry.m_Style->m_Name == wanted )
		{
			wanted = "My " + wanted;
			break;
		}
	}
	copy["name"] = wanted;
	const std::string id = m_pModes->SaveNew( copy );
	if ( id.empty() )
	{
		Say( L"The mode could not be saved in " + m_pModes->Folder().wstring(), true );
		return;
	}
	m_pModes->Select( id );
	Open( id );
	Fill();
	Say( L"Saved as a new mode. Give it its own name if you like.", false );
	SetFocus( m_Name );
	SendMessageW( m_Name, EM_SETSEL, 0, -1 );
}

void SEModeEditor::Reset()
{
	const wchar_t* question =
	    m_bBuiltIn ? L"Go back to how this mode came with the app? Your changes to it will be lost." : L"Delete this mode? This cannot be undone.";
	if ( MessageBoxW( m_Window, question, L"Customize", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2 ) != IDYES )
	{
		return;
	}
	if ( !m_pModes->RemoveFile( m_Id ) )
	{
		Say( L"The mode's file could not be removed.", true );
		return;
	}
	if ( m_bBuiltIn )
	{
		Open( m_Id );
		Fill();
		Say( L"Back to the original.", false );
	}
	else
	{
		m_Saved = m_Doc.Dump(); // nothing left to save
		SendMessageW( m_Window, WM_CLOSE, 0, 0 );
	}
}

void SEModeEditor::ChooseModeFont()
{
	HMENU menu = CreatePopupMenu();
	AppendMenuW( menu, MF_STRING, 1, L"Pixel letters" );
	AppendMenuW( menu, MF_STRING, 2, L"Choose a font..." );
	const int choice = PopUp( menu, m_FontButton );
	if ( choice == 1 )
	{
		Change( 0,
		        [&]
		        {
			        m_Doc["font"] = SEJson::MakeObject();
			        m_Doc["font"]["face"] = "pixel";
		        } );
	}
	else if ( choice == 2 )
	{
		LOGFONTW font{};
		const SEJson* now = m_Doc.Find( "font" );
		const SEJson *face = now ? now->Find( "face" ) : nullptr, *height = now ? now->Find( "height" ) : nullptr,
		             *bold = now ? now->Find( "bold" ) : nullptr;
		wcsncpy_s( font.lfFaceName, Wide( face && face->m_Text != "pixel" ? face->m_Text : "Segoe UI" ).c_str(), _TRUNCATE );
		// The dialog works in points; one stands for one of the bar's pixels.
		HDC dc = GetDC( nullptr );
		const int perInch = GetDeviceCaps( dc, LOGPIXELSY );
		ReleaseDC( nullptr, dc );
		font.lfHeight = -MulDiv( height ? static_cast<int>( height->m_dNumber ) : 32, perInch, 72 );
		font.lfWeight = bold && bold->m_dNumber != 0 ? FW_BOLD : FW_NORMAL;
		CHOOSEFONTW dialog{};
		dialog.lStructSize = sizeof( dialog );
		dialog.hwndOwner = m_Window;
		dialog.lpLogFont = &font;
		dialog.nSizeMin = 8;
		dialog.nSizeMax = 56;
		dialog.Flags = CF_SCREENFONTS | CF_INITTOLOGFONTSTRUCT | CF_LIMITSIZE | CF_NOVERTFONTS | CF_NOSCRIPTSEL;
		if ( !ChooseFontW( &dialog ) )
		{
			return;
		}
		Change( 0,
		        [&]
		        {
			        SEJson chosen = SEJson::MakeObject();
			        chosen["face"] = Narrow( font.lfFaceName );
			        chosen["height"] = dialog.iPointSize / 10;
			        chosen["bold"] = font.lfWeight >= FW_SEMIBOLD;
			        m_Doc["font"] = chosen;
		        } );
	}
	FillFont();
}

void SEModeEditor::MakeFolder( const SEModeLibrary* _pModes )
{
	const std::wstring folder = _pModes->Folder().wstring();
	CreateDirectoryW( folder.substr( 0, folder.find_last_of( L'\\', folder.size() - 2 ) ).c_str(), nullptr );
	CreateDirectoryW( folder.c_str(), nullptr );
}

void SEModeEditor::EditFile( HWND _Owner, const SEModeLibrary* _pModes, const std::string& _Id )
{
	const std::wstring file = _pModes->FileOf( _Id ).wstring();
	if ( GetFileAttributesW( file.c_str() ) == INVALID_FILE_ATTRIBUTES )
	{
		// a built-in mode, not changed yet
		MakeFolder( _pModes );
		const std::string text = _pModes->Find( _Id ).m_Json.Dump();
		HANDLE made = CreateFileW( file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, 0, nullptr );
		DWORD written = 0;
		if ( made != INVALID_HANDLE_VALUE )
		{
			WriteFile( made, text.data(), static_cast<DWORD>( text.size() ), &written, nullptr );
			CloseHandle( made );
		}
	}
	ShellExecuteW( _Owner, L"open", L"notepad.exe", ( L"\"" + file + L"\"" ).c_str(), nullptr, SW_SHOWNORMAL );
}
