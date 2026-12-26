// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

/// Just enough JSON: read, change and write back in a tidy, readable form.
struct SEJson
{
	enum eSEType
	{
		Null,
		Bool,
		Number,
		String,
		Array,
		Object
	};

	SEJson() = default;

	SEJson( bool _bValue ) : m_Type( Bool ), m_dNumber( _bValue ) {}

	SEJson( int _iValue ) : m_Type( Number ), m_dNumber( _iValue ) {}

	SEJson( double _dValue ) : m_Type( Number ), m_dNumber( _dValue ) {}

	SEJson( std::string _Value ) : m_Type( String ), m_Text( std::move( _Value ) ) {}

	SEJson( const char* _szValue ) : m_Type( String ), m_Text( _szValue ) {}

	static SEJson MakeArray()
	{
		SEJson j;
		j.m_Type = Array;
		return j;
	}

	static SEJson MakeObject()
	{
		SEJson j;
		j.m_Type = Object;
		return j;
	}

	const SEJson* Find( const std::string& _Name ) const;
	SEJson& operator[]( const std::string& _Name ); // adds it if missing
	void Remove( const std::string& _Name );

	/// Throws SEJsonError.
	static SEJson Parse( const std::string& _Text );
	std::string Dump() const;

	eSEType m_Type = Null;
	double m_dNumber = 0;
	std::string m_Text;
	std::vector<SEJson> m_Items;
	std::vector<std::pair<std::string, SEJson>> m_Members; // in the order written
};

struct SEJsonError : std::runtime_error
{
	using std::runtime_error::runtime_error;
};
