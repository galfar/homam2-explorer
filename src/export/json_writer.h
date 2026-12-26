#pragma once

#include <cstdio>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace h2::detail
{
    // Builds an indented JSON text. Arrays of numbers stay on one line, so that lists of frames are easy to read.
    class JsonWriter
    {
    public:
        // The key is empty for the outermost object and for objects in an array.
        void beginObject( const std::string_view key = {} )
        {
            begin( key, '{' );
        }

        // For long lists of small objects, each takes only one line.
        void beginLineObject( const std::string_view key = {} )
        {
            begin( key, '{' );
            _lineDepth = _depth;
        }

        void endObject()
        {
            end( '}' );
        }

        void beginArray( const std::string_view key )
        {
            begin( key, '[' );
        }

        void endArray()
        {
            end( ']' );
        }

        void value( const std::string_view key, const std::string_view text )
        {
            startItem( key );
            appendString( text );
        }

        template <typename Number, typename = std::enable_if_t<std::is_arithmetic_v<Number>>>
        void value( const std::string_view key, const Number number )
        {
            startItem( key );
            appendNumber( number );
        }

        template <typename Number, typename = std::enable_if_t<std::is_arithmetic_v<Number>>>
        void value( const std::string_view key, const std::vector<Number> & numbers )
        {
            startItem( key );
            _text += '[';
            for ( size_t i = 0; i < numbers.size(); ++i ) {
                _text += i == 0 ? "" : ", ";
                appendNumber( numbers[i] );
            }
            _text += ']';
        }

        const std::string & text() const
        {
            return _text;
        }

    private:
        void begin( const std::string_view key, const char bracket )
        {
            startItem( key );
            _text += bracket;
            ++_depth;
            _isFirst = true;
        }

        void end( const char bracket )
        {
            --_depth;
            if ( !_isFirst ) {
                newLine();
            }
            if ( _depth < _lineDepth ) {
                _lineDepth = 0;
            }
            _text += bracket;
            _isFirst = false;
            if ( _depth == 0 ) {
                _text += '\n';
            }
        }

        void startItem( const std::string_view key )
        {
            if ( _depth > 0 ) {
                if ( !_isFirst ) {
                    _text += ',';
                }
                newLine();
            }
            _isFirst = false;
            if ( !key.empty() ) {
                appendString( key );
                _text += ": ";
            }
        }

        template <typename Number>
        void appendNumber( const Number number )
        {
            if constexpr ( std::is_same_v<Number, bool> ) {
                _text += number ? "true" : "false";
            }
            else {
                _text += std::to_string( number );
            }
        }

        void newLine()
        {
            if ( _lineDepth != 0 ) {
                _text += ' ';
                return;
            }
            _text += '\n';
            _text.append( _depth * 2, ' ' );
        }

        void appendString( const std::string_view text )
        {
            _text += '"';
            for ( const char c : text ) {
                if ( c == '"' || c == '\\' ) {
                    _text += '\\';
                    _text += c;
                }
                else if ( static_cast<unsigned char>( c ) < 0x20 ) {
                    char escaped[8];
                    std::snprintf( escaped, sizeof( escaped ), "\\u%04x", static_cast<unsigned>( c ) );
                    _text += escaped;
                }
                else {
                    _text += c;
                }
            }
            _text += '"';
        }

        std::string _text;
        size_t _depth = 0;
        size_t _lineDepth = 0; // of the object that takes one line, 0 if there is none
        bool _isFirst = true;
    };
}
