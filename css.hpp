// License: MIT
// based on https://github.com/reworkcss/css-parse & https://github.com/reworkcss/css-stringify

#pragma once

#include <functional>
#include <regex>
#include <memory>
#include <string>
#include <utility>
#include <vector>


namespace CSS {

class StyleSheet {
  // data objects
  class Node
  {
    virtual std::string to_string( StyleSheet *sheet ) const = 0;
  };
  using NodePtr = std::shared_ptr< Node >;
  using NodeList = std::vector< NodePtr >;
  using StringList = std::vector< std::string >;

  static std::string trim( const std::string& s, const std::string& whitespace = "\r\n \t" );

  int level_;
  NodeList rules_;

  typedef std::string (*decorator_f)(const std::string&)

  decorator_f selector_decorator_;

  StyleSheet( decorator_f selector_decorator = nullptr );

  void indent( const int level );
  std::string indent() const;

  std::string to_string( const NodeList& nodes, const std::string& delim = "\n\n" );
  std::string to_string();

  class SimpleNode
    :    public Node
  {
    std::string tag_, name_;
    SimpleNode( const std::string& tag, const std::string& name );
    virtual std::string to_string( StyleSheet *sheet ) const;
  };

  class Namespace : public SimpleNode { Namespace( const std::string& name ); };
  class Import : public SimpleNode { Import( const std::string& name ); };
  class Charset : public SimpleNode { Charset( const std::string& name ); };
  class Comment
      :    public Node
  {
    std::string text_;
    Comment( const std::string& s );
    virtual std::string to_string( StyleSheet *sheet ) const;
  }; 

  class RuleSet
      :    public SimpleNode
  {
    std::string vendor_;
    NodeList rules_;
    RuleSet( const std::string& tag, const std::string& name, NodeList&& rules, const std::string& vendor = "" );
    std::string to_string( StyleSheet *sheet ) const;
  };

  class Media : public RuleSet { Media( const std::string& name, NodeList&& rules ); };
  class Supports : public RuleSet { Supports( const std::string& name, NodeList&& rules ); };
  class Document : public RuleSet { Document( const std::string& name, const std::string& vendor, NodeList&& rules ); };
  class Host : public RuleSet { Host( NodeList&& rules ); };

  class Declaration
      :    public Node
  {
    std::string name_, value_;
    Declaration( const std::string& name, const std::string& value );
    virtual std::string to_string( StyleSheet *sheet ) const;
  };

  class Keyframe
      :    public Node 
  {
    StringList values_;
    NodeList declarations_;

    Keyframe( StringList&& values, NodeList&& declarations );
    std::string to_string( StyleSheet *sheet ) const;
  };
  
  class Keyframes
      :     public RuleSet
  { 
    Keyframes( const std::string& name, const std::string& vendor, NodeList&& keyframes );
    std::string to_string( StyleSheet *sheet ) const;
  };

  class Rule
      :    public Node
  {
    StringList selectors_;
    NodeList declarations_;

    Rule( StringList&& sel, NodeList&& decls );
    std::string to_string( StyleSheet *sheet ) const;
  };

  class Page
      :    public Rule
  {
    Page( StringList&& sel, NodeList&& decls );
    std::string to_string( StyleSheet *sheet ) const;
  };
 
  class Parser {
    using RE = std::regex;
    static const RE commentre_ = RE(R"raw(/\*[^\*]*\*+([^/\*][^\*]*\*+)*/)raw");

    long pos_;
    std::string css_;
    Parser( const std::string& css );

    long length() const;
    char char_at( const int i ) const;

    NodeList rules();

    typedef typename std::pair< bool, std::smatch > search_result_t;

    std::pair< bool, std::smatch > search( const std::regex& re );
    std::pair< bool, std::smatch > search( const std::regex& re, std::smatch& m );

    void error( const std::string& msg );

    template < typename N >
    NodePtr P( const N& node ) {
      this->whitespace();
      return std::dynamic_pointer_cast<Node>(node);
    }

    bool whitespace();
    bool open();
    bool close();

    static std::vector< std::string > split( const std::string& s, char delim );

    template < typename T >
    static void concat( std::vector< T >& des, std::vector< T >&& src) {
        des.insert(des.end(), std::make_move_iterator(src.begin()), std::make_move_iterator(src.end()));
    }

    NodeList comments( NodeList& rules );
    NodeList comments( NodeList *_rules = nullptr );
    NodePtr comment();

    StringList selector();

    NodeList declarations( const bool braced = true );

    NodePtr keyframe();

    NodePtr atkeyframes();
    NodePtr atsupports();  
    NodePtr athost();
    NodePtr atmedia();
    NodePtr atpage();
    NodePtr atdocument();
  
    template < typename T >
    NodePtr _atrule( const std::string& tag ) {
      std::smatch m; 
      bool found =  this->search(StyleSheet::Parser::RE("^@" + tag + " *([^;\n]+);"), m);
      if ( !found ) return nullptr;
      
      auto name = this->trim(m[1]);
      return this->P(std::make_shared<T>(name));
    }

    NodePtr atimport();
    NodePtr atcharset();
    NodePtr atnamespace();
    NodePtr atrule();

    NodePtr rule();
  };

  int parse( const std::string& css );

  NodeList parse_style( const std::string& style );
};

} // namespace CSS