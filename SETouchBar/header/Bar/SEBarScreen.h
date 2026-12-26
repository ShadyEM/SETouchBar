// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <Modes/SEModeStyle.h>

/// Lays out rows of keys on the bar and draws them in the chosen mode.

/// Letters beyond plain ASCII that the font has as pictures.
namespace SEIcon
{
constexpr char Sun[] = "\x01", Previous[] = "\x02", Next[] = "\x03", Play[] = "\x04", Pause[] = "\x05", Speaker[] = "\x06", Shift[] = "\x07",
               Backspace[] = "\x08";
}

struct SEFace
{
	std::string m_Label;
	SEColor m_Color = SEInk::White;
	bool m_bTicker = false; // takes the spare room and scrolls its label
};

class SEBarScreen
{
public:
	SEBarScreen( int _iWidth, int _iHeight ) : m_Canvas( _iWidth, _iHeight ) {}

	/// On a wide bar, keeps the keys together in the middle instead of
	/// stretching them over all of it. Call before SetFaces.
	void KeepTogether( bool _bTogether ) { m_bTogether = _bTogether; }

	/// Changes the look; call SetFaces afterwards. _bAnnounce: show its name first.
	void SetMode( std::shared_ptr<const SEModeStyle> _Style, bool _bAnnounce, int _iFrame );
	/// Shows other keys. Keys that do not fit are left out, from the end but
	/// never the last _iKeepLast. Returns the indexes of the ones shown.
	/// _bWipeIn: they appear from the left rather than at once.
	std::vector<int> SetFaces( const std::vector<SEFace>& _Faces, int _iKeepLast, int _iFrame, bool _bWipeIn );
	/// Changes a label in place, for example play to pause.
	void SetLabel( int _iPosition, const std::string& _Label );

	int KeyAt( int _iX ) const; // position among the shown keys, or -1 beside them

	/// Where the keys begin and end. Beside them is only background.
	std::pair<int, int> KeysSpan( int _iFrame ) const;

	void Flash( int _iPosition, int _iFrame );
	/// _iBrightness: 0 (off) to 256. _iHover: the key under the mouse, or -1.
	const SEColor* Render( int _iFrame, const std::set<int>& _Held, const SEMusicFrame* _pMusic, int _iBrightness, int _iHover = -1 );

private:
	struct SEKeySlot
	{
		SEFace m_Face;
		SETextPicture m_Text;
		int m_iLeft, m_iWidth, m_iFlashUntil;
	};

	void Highlight( const SEKeySlot& _Slot );

	SETextPicture Picture( const SEFace& _Face ) const;

	SECanvas m_Canvas;
	bool m_bTogether = false;
	std::shared_ptr<const SEModeStyle> m_Style;
	int m_iShownAt = 0, m_iAnnounceUntil = 0;
	SETextPicture m_Name;
	std::vector<SEKeySlot> m_Slots;
};
