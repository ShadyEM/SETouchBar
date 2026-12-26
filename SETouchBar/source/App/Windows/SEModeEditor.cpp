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

void SEModeEditor::Edit( HWND _Owner, SEModeLibrary* _pModes, SEMusicAnalyzer* _pMusic, const std::string& _Id )
{
	SEModeEditor editor( _Owner, _pModes, _pMusic );
	editor.Open( _Id );
	editor.Run();
}

SEModeEditor::SEModeEditor( HWND _Owner, SEModeLibrary* _pModes, SEMusicAnalyzer* _pMusic )
    : m_Owner( _Owner ), m_pModes( _pModes ), m_pMusic( _pMusic )
{
}

SEModeEditor::~SEModeEditor()
{
	m_pModes->SetDraft( nullptr );
	if ( m_Font )
	{
		DeleteObject( m_Font );
	}
	if ( m_Bold )
	{
		DeleteObject( m_Bold );
	}
}

void SEModeEditor::Run()
{
	WNDCLASSW type{};
	type.lpfnWndProc = Procedure;
	type.hInstance = GetModuleHandleW( nullptr );
	type.lpszClassName = SETOUCHBAR_EDITOR_CLASS;
	type.hCursor = LoadCursorW( nullptr, MAKEINTRESOURCEW( 32512 ) ); // arrow
	type.hbrBackground = GetSysColorBrush( COLOR_WINDOW );
	RegisterClassW( &type );
	CreateWindowExW( 0, SETOUCHBAR_EDITOR_CLASS, L"", WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN, 0, 0, 100, 100, m_Owner, nullptr,
	                 type.hInstance, this );
	if ( !m_Window )
	{
		return;
	}
	EnableWindow( m_Owner, FALSE );
	ShowWindow( m_Window, SW_SHOW );
	MSG message;
	while ( m_Window )
	{
		const BOOL got = GetMessageW( &message, nullptr, 0, 0 );
		if ( got <= 0 )
		{
			PostQuitMessage( static_cast<int>( message.wParam ) ); // for the main loop
			break;
		}
		if ( message.message == WM_KEYDOWN && GetKeyState( VK_CONTROL ) < 0 && m_Window &&
		     ( message.hwnd == m_Window || IsChild( m_Window, message.hwnd ) ) )
		{
			if ( message.wParam == 'S' )
			{
				Command( SETOUCHBAR_SAVE, 0 );
				continue;
			}
			wchar_t type_name[8] = L"";
			GetClassNameW( message.hwnd, type_name, 8 );
			if ( message.wParam == 'Z' && _wcsicmp( type_name, L"Edit" ) != 0 )
			{
				Command( SETOUCHBAR_UNDO, 0 );
				continue;
			}
		}
		if ( m_Window && IsDialogMessageW( m_Window, &message ) )
		{
			continue;
		}
		TranslateMessage( &message );
		DispatchMessageW( &message );
	}
}

LRESULT CALLBACK SEModeEditor::Procedure( HWND _Window, UINT _uiMessage, WPARAM _W, LPARAM _L )
{
	if ( _uiMessage == WM_NCCREATE )
	{
		auto* editor = static_cast<SEModeEditor*>( reinterpret_cast<CREATESTRUCTW*>( _L )->lpCreateParams );
		editor->m_Window = _Window;
		SetWindowLongPtrW( _Window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>( editor ) );
	}
	auto* editor = reinterpret_cast<SEModeEditor*>( GetWindowLongPtrW( _Window, GWLP_USERDATA ) );
	return editor ? editor->Handle( _uiMessage, _W, _L ) : DefWindowProcW( _Window, _uiMessage, _W, _L );
}

LRESULT SEModeEditor::Handle( UINT _uiMessage, WPARAM _W, LPARAM _L )
{
	switch ( _uiMessage )
	{
	case WM_CREATE:
		Create();
		return 0;
	case WM_TIMER:
	{
		HDC dc = GetDC( m_Window );
		PaintPreview( dc );
		ReleaseDC( m_Window, dc );
		return 0;
	}
	case WM_PAINT:
	{
		PAINTSTRUCT paint;
		HDC dc = BeginPaint( m_Window, &paint );
		PaintPreview( dc );
		PaintIcon( dc );
		EndPaint( m_Window, &paint );
		return 0;
	}
	case WM_CTLCOLORSTATIC:
		SetBkMode( reinterpret_cast<HDC>( _W ), TRANSPARENT );
		if ( reinterpret_cast<HWND>( _L ) == m_Message && m_bIsError )
		{
			SetTextColor( reinterpret_cast<HDC>( _W ), RGB( 190, 0, 0 ) );
		}
		return reinterpret_cast<LRESULT>( GetSysColorBrush( COLOR_WINDOW ) );
	case WM_DRAWITEM:
		DrawSwatch( *reinterpret_cast<const DRAWITEMSTRUCT*>( _L ) );
		return TRUE;
	case WM_HSCROLL:
		Slid( reinterpret_cast<HWND>( _L ) );
		return 0;
	case WM_COMMAND:
		if ( !m_bFilling )
		{
			Command( LOWORD( _W ), HIWORD( _W ) );
		}
		return 0;
	case SETOUCHBAR_REBUILD:
		ShowLayer();
		return 0;
	case WM_LBUTTONDOWN:
	case WM_RBUTTONDOWN:
		Pressed( GetX( _L ), GetY( _L ), _uiMessage == WM_RBUTTONDOWN );
		return 0;
	case WM_MOUSEMOVE:
		if ( m_bPainting && ( _W & ( MK_LBUTTON | MK_RBUTTON ) ) )
		{
			PaintCell( GetX( _L ), GetY( _L ) );
		}
		return 0;
	case WM_LBUTTONUP:
	case WM_RBUTTONUP:
		m_bPainting = false;
		m_Held.clear();
		if ( GetCapture() == m_Window )
		{
			ReleaseCapture();
		}
		return 0;
	case WM_CLOSE:
		if ( !MayLeave() )
		{
			return 0;
		}
		m_pModes->SetDraft( nullptr );
		EnableWindow( m_Owner, TRUE ); // before closing, so that it comes to the front
		DestroyWindow( m_Window );
		return 0;
	case WM_DESTROY:
		EnableWindow( m_Owner, TRUE );
		m_Window = nullptr;
		return 0;
	}
	return DefWindowProcW( m_Window, _uiMessage, _W, _L );
}

HWND SEModeEditor::Control( const wchar_t* _wszType, const std::wstring& _Text, DWORD _dwStyle, int _iId, int _iX, int _iY, int _iW, int _iH,
                            bool _bBold )
{
	const DWORD edge = wcscmp( _wszType, L"EDIT" ) == 0 || wcscmp( _wszType, L"LISTBOX" ) == 0 ? WS_EX_CLIENTEDGE : 0;
	HWND made = CreateWindowExW( edge, _wszType, _Text.c_str(), WS_CHILD | WS_VISIBLE | _dwStyle, Scaled( _iX ), Scaled( _iY ), Scaled( _iW ),
	                             Scaled( _iH ), m_Window, reinterpret_cast<HMENU>( static_cast<INT_PTR>( _iId ) ), nullptr, nullptr );
	SendMessageW( made, WM_SETFONT, reinterpret_cast<WPARAM>( _bBold ? m_Bold : m_Font ), FALSE );
	return made;
}

HWND SEModeEditor::Label( const std::wstring& _Text, int _iX, int _iY, int _iW, int _iH, bool _bBold )
{
	return Control( L"STATIC", _Text, SS_NOPREFIX, 0, _iX, _iY, _iW, _iH, _bBold );
}

HWND SEModeEditor::Button( const std::wstring& _Text, int _iId, int _iX, int _iY, int _iW )
{
	return Control( L"BUTTON", _Text, WS_TABSTOP, _iId, _iX, _iY, _iW, 28, false );
}

void SEModeEditor::Create()
{
	m_iDpi = static_cast<int>( GetDpiForWindow( m_Owner ) );
	const auto font = [&]( int _iWeight )
	{
		return CreateFontW( -Scaled( 13 ), 0, 0, 0, _iWeight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
		                    CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI" );
	};
	m_Font = font( FW_NORMAL );
	m_Bold = font( FW_SEMIBOLD );

	Label( L"Press a key above to see it held down.", 16, 66, 400, 18, false );
	Label( L"Name", 16, 96, 230, 18, true );
	m_Name = Control( L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL, SETOUCHBAR_NAME, 16, 114, 230, 24, false );
	Label( L"Font", 16, 148, 230, 18, true );
	m_FontButton = Button( L"", SETOUCHBAR_FONT, 16, 166, 230 );
	m_TitleCase = Control( L"BUTTON", L"Write Esc rather than ESC", WS_TABSTOP | BS_AUTOCHECKBOX, SETOUCHBAR_TITLE_CASE, 16, 200, 230, 22, false );
	Label( L"Room around the text", 16, 228, 230, 18, true );
	m_Margin = Control( TRACKBAR_CLASSW, L"", WS_TABSTOP | TBS_NOTICKS, SETOUCHBAR_MARGIN, 10, 244, 240, 24, false );
	SendMessageW( m_Margin, TBM_SETRANGE, FALSE, MAKELPARAM( 0, 120 ) );
	Label( L"Icon", 16, 272, 230, 18, true );
	Label( L"Right-click a color to change it", 60, 272, 190, 18, false );

	Label( L"Layers, drawn from top to bottom", 262, 96, 230, 18, true );
	m_Layers = Control( L"LISTBOX", L"", WS_TABSTOP | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT, SETOUCHBAR_LAYERS, 262, 114, 230, 364, false );
	Button( L"Add...", SETOUCHBAR_ADD, 262, 486, 74 );
	Button( L"Copy", SETOUCHBAR_COPY, 340, 486, 74 );
	Button( L"Remove", SETOUCHBAR_REMOVE, 418, 486, 74 );
	Button( L"Up", SETOUCHBAR_UP, 262, 518, 74 );
	Button( L"Down", SETOUCHBAR_DOWN, 340, 518, 74 );
	m_Undo = Button( L"Undo", SETOUCHBAR_UNDO, 418, 518, 74 );

	m_Heading = Label( L"", SETOUCHBAR_RIGHT, 96, 396, 18, true );
	m_Help = Label( L"", SETOUCHBAR_RIGHT, 114, 396, 20, false );
	m_Message = Control( L"STATIC", L"", SS_NOPREFIX, SETOUCHBAR_MESSAGE, 16, 562, 888, 20, false );
	Button( L"Save", SETOUCHBAR_SAVE, 16, 594, 100 );
	Button( L"Save as new mode", SETOUCHBAR_SAVE_NEW, 124, 594, 150 );
	m_Reset = Button( L"", SETOUCHBAR_RESET, 282, 594, 150 );
	Button( L"Edit as text...", SETOUCHBAR_TEXT, 440, 594, 120 );
	Button( L"Open folder", SETOUCHBAR_FOLDER, 568, 594, 120 );
	Button( L"Close", IDCANCEL, 804, 594, 100 );

	RECT size{ 0, 0, Scaled( SETOUCHBAR_WIDTH ), Scaled( SETOUCHBAR_HEIGHT ) }, at;
	AdjustWindowRectExForDpi( &size, static_cast<DWORD>( GetWindowLongW( m_Window, GWL_STYLE ) ), FALSE, 0, static_cast<UINT>( m_iDpi ) );
	GetWindowRect( m_Owner, &at );
	MONITORINFO monitor{ sizeof( monitor ), {}, {}, 0 };
	GetMonitorInfoW( MonitorFromWindow( m_Owner, MONITOR_DEFAULTTONEAREST ), &monitor );
	const int w = size.right - size.left, h = size.bottom - size.top;
	const int x = std::max( monitor.rcWork.left, std::min<LONG>( ( at.left + at.right - w ) / 2, monitor.rcWork.right - w ) );
	const int y = std::max( monitor.rcWork.top, std::min<LONG>( ( at.top + at.bottom - h ) / 2, monitor.rcWork.bottom - h ) );
	SetWindowPos( m_Window, nullptr, x, y, w, h, SWP_NOZORDER );
	Fill();
	SetTimer( m_Window, 1, 40, nullptr );
}

void SEModeEditor::Command( int _iId, int _iNotice )
{
	if ( _iId >= SETOUCHBAR_FIRST_ROW )
	{
		const int row = ( _iId - SETOUCHBAR_FIRST_ROW ) / 100, part = ( _iId - SETOUCHBAR_FIRST_ROW ) % 100;
		if ( row >= static_cast<int>( m_Rows.size() ) )
		{
			return;
		}
		if ( part >= 10 && _iNotice == BN_CLICKED )
		{
			SwatchPressed( row, part - 10 );
		}
		if ( part == 1 && _iNotice == EN_CHANGE )
		{
			const std::wstring text = WindowText( m_Rows[static_cast<std::size_t>( row )].m_Number );
			if ( !text.empty() && text != L"-" )
			{
				SetNumber( row, _wtoi( text.c_str() ), false );
			}
		}
		return;
	}
	switch ( _iId )
	{
	case SETOUCHBAR_NAME:
		if ( _iNotice == EN_CHANGE )
		{
			Change( SETOUCHBAR_NAME, [&] { m_Doc["name"] = Narrow( WindowText( m_Name ) ); } );
		}
		break;
	case SETOUCHBAR_FONT:
		ChooseModeFont();
		break;
	case SETOUCHBAR_TITLE_CASE:
		Change( 0, [&] { m_Doc["titleCase"] = SendMessageW( m_TitleCase, BM_GETCHECK, 0, 0 ) != 0; } );
		break;
	case SETOUCHBAR_LAYERS:
		if ( _iNotice == LBN_SELCHANGE )
		{
			const LRESULT at = SendMessageW( m_Layers, LB_GETCURSEL, 0, 0 );
			if ( at < 0 || at >= static_cast<LRESULT>( m_Places.size() ) )
			{
				break;
			}
			m_iGroup = m_Places[static_cast<std::size_t>( at )].first;
			m_iIndex = m_Places[static_cast<std::size_t>( at )].second;
			m_iLastChange = 0;
			ShowLayer();
		}
		break;
	case SETOUCHBAR_WHEN:
		if ( _iNotice == CBN_SELCHANGE )
		{
			const LRESULT at = SendMessageW( m_When, CB_GETCURSEL, 0, 0 );
			std::wstring text( static_cast<std::size_t>( SendMessageW( m_When, CB_GETLBTEXTLEN, static_cast<WPARAM>( at ), 0 ) ) + 1, L'\0' );
			text.resize( static_cast<std::size_t>(
			    SendMessageW( m_When, CB_GETLBTEXT, static_cast<WPARAM>( at ), reinterpret_cast<LPARAM>( text.data() ) ) ) );
			Change( 0,
			        [&]
			        {
				        if ( SEJson* target = Layer() )
				        {
					        if ( at == 0 )
					        {
						        target->Remove( "when" );
					        }
					        else
					        {
						        ( *target )["when"] = Narrow( text );
					        }
				        }
			        } );
			FillLayers();
		}
		break;
	case SETOUCHBAR_ADD:
		AddLayer();
		break;
	case SETOUCHBAR_REMOVE:
	case SETOUCHBAR_UP:
	case SETOUCHBAR_DOWN:
	case SETOUCHBAR_COPY:
		Arrange( _iId );
		break;
	case SETOUCHBAR_UNDO:
		if ( m_History.empty() )
		{
			break;
		}
		m_Doc = m_History.back();
		m_History.pop_back();
		m_iLastChange = 0;
		Fill();
		break;
	case SETOUCHBAR_SAVE:
		Save();
		break;
	case SETOUCHBAR_SAVE_NEW:
		SaveAsNew();
		break;
	case SETOUCHBAR_RESET:
		Reset();
		break;
	case SETOUCHBAR_TEXT:
	{
		if ( IsUnsaved() && !Save() )
		{
			break;
		}
		const HWND owner = m_Owner;
		const std::string mode = m_Id;
		const SEModeLibrary* pModes = m_pModes;
		SendMessageW( m_Window, WM_CLOSE, 0, 0 );
		EditFile( owner, pModes, mode );
		break;
	}
	case SETOUCHBAR_FOLDER:
		MakeFolder( m_pModes );
		ShellExecuteW( m_Window, L"open", m_pModes->Folder().c_str(), nullptr, nullptr, SW_SHOWNORMAL );
		break;
	case IDCANCEL:
		SendMessageW( m_Window, WM_CLOSE, 0, 0 );
		break;
	}
}

void SEModeEditor::PaintPreview( HDC _Dc )
{
	if ( m_Style )
	{
		const SEMusicFrame music = m_pMusic->GetFrame();
		DrawScreen( _Dc, ScaledArea( SETOUCHBAR_PREVIEW_AREA ), m_Preview, PreviewWidth, PreviewHeight, m_Held, &music );
	}
}
