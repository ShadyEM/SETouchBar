// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

#include <Modes/SEModeStyle.h>

/// The visual modes: the ones built in, and the user's own and changed ones,
/// which are JSON files in a folder. Safe to use from several threads.
struct SEModeEntry
{
	std::string m_Id; // the file's name, without .json
	bool m_bBuiltIn = false;
	bool m_bChanged = false; // has a file in the user's folder
	SEJson m_Json;
	std::shared_ptr<const SEModeStyle> m_Style;
	std::string m_Error; // what is wrong with the user's file, if anything
};

class SEModeLibrary
{
public:
	explicit SEModeLibrary( std::filesystem::path _Folder );

	/// Reads the user's files again if any was added, changed or removed.
	/// Returns whether that was so.
	bool Refresh();
	std::vector<SEModeEntry> List() const;            // by name
	SEModeEntry Find( const std::string& _Id ) const; // without a style if there is none

	std::string CurrentId() const;
	void Select( const std::string& _Id );
	void Next();

	/// What the bar should show. A draft, while one is being edited, comes first.
	std::shared_ptr<const SEModeStyle> Current() const;

	std::shared_ptr<const SEModeStyle> Plain() const { return m_Plain; }

	void SetDraft( std::shared_ptr<const SEModeStyle> _Style );

	bool Save( const std::string& _Id, const SEJson& _Json );
	std::string SaveNew( const SEJson& _Json );       // returns its id, or nothing if it failed
	bool RemoveFile( const std::string& _Id );        // resets a built-in mode, deletes any other
	static SEJson Original( const std::string& _Id ); // of a built-in mode
	static std::string BuiltInId( int _iIndex );

	const std::filesystem::path& Folder() const { return m_Folder; }

	std::filesystem::path FileOf( const std::string& _Id ) const;

private:
	void Load();
	std::string Signature() const;

	const std::filesystem::path m_Folder;
	std::shared_ptr<const SEModeStyle> m_Plain;
	mutable std::mutex m_Mutex;
	std::vector<SEModeEntry> m_Entries;
	std::string m_Current, m_Signature;
	std::shared_ptr<const SEModeStyle> m_Draft;
};
