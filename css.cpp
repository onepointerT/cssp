// License: MIT
// based on https://github.com/reworkcss/css-parse & https://github.com/reworkcss/css-stringify

#include "css.hpp"

#include <iostream>
#include <sstream>


namespace CSS {

std::string StyleSheet::trim( const std::string& s, const std::string& whitespace ) {
    const auto first = s.find_first_not_of(whitespace);
    if (first == std::string::npos) return "";

    const auto last = s.find_last_not_of(whitespace);
    const auto range = last - first + 1;
    return s.substr(first, range);
}

StyleSheet::StyleSheet( decorator_f selector_decorator )
    :   level_(0)
    ,   rules_()
    ,   selector_decorator_( selector_decorator )
{}

void StyleSheet::indent( const int level ) {
    this->level_ += level;
}


std::string StyleSheet::indent() const {
    std::string s;
    for ( int i = 0; i < this->level_; ++i ) { s += ' '; }
    return s;
}

std::string StyleSheet::to_string( const NodeList& nodes, const std::string& delim ) {
    std::string s;
    for ( auto& node: nodes ) {
        if (!s.empty()) s += delim;
        s += node->to_string(this);
    }
    return s;
}

std::string StyleSheet::to_string() {
    return this->to_string(this->rules_);
}

StyleSheet::SimpleNode::SimpleNode( const std::string& tag, const std::string& name )
    :   tag_(tag)
    ,   name_(name)
{}

std::string StyleSheet::SimpleNode::to_string( StyleSheet *sheet ) const {
    return "@" + this->tag_ +  " " + this->name_ + ";";
}


StyleSheet::Namespace::Namespace( const std::string& name )
    :   SimpleNode("namespace", name)
{}

StyleSheet::Import::Import( const std::string& name )
    :   SimpleNode("import", name)
{}
  
StyleSheet::Charset::Charset( const std::string& name )
    :   SimpleNode("charset", name)
{}


StyleSheet::Comment::Comment(const std::string& s)
    :   text_(s)
{}

std::string StyleSheet::Comment::to_string( StyleSheet *sheet ) const {
  return "/*" + text_ + "*/";
}


StyleSheet::RuleSet::RuleSet( const std::string& tag, const std::string& name
                            , NodeList&& rules, const std::string& vendor )
    :   SimpleNode(tag, name)
    ,   vendor_(vendor)
    ,   rules_(rules)
{}


std::string StyleSheet::RuleSet::to_string( StyleSheet *sheet )  const {
    std::string s = "@" + this->vendor_ + this->tag_ + " " + this->name_ + " {\n";
    sheet->indent(1); 
    for ( auto rule : this->rules_ ) {
        s += rule->to_string(sheet);
        if (! s.empty()) s += "\n\n";
    }
    sheet->indent(-1); 
    s += "\n}";
    return s;
} 

StyleSheet::Media::Media( const std::string& name, NodeList&& rules )
    :   RuleSet( "media", name, std::forward<NodeList>(rules) )
{}


StyleSheet::Supports::Supports( const std::string& name, NodeList&& rules )
    :   RuleSet( "supports", name, std::forward<NodeList>(rules) )
{}


StyleSheet::Document::Document( const std::string& name, const std::string& vendor
                              , NodeList&& rules )
    :   RuleSet( "document", name, std::forward<NodeList>(rules), vendor )
{}


StyleSheet::Host::Host( NodeList&& rules )
    :   RuleSet( "host", "", std::forward<NodeList>(rules) )
{}


StyleSheet::Declaration::Declaration( const std::string& name, const std::string& value )
    :   name_(name)
    ,   value_(value)
{}


std::string StyleSheet::Declaration::to_string( StyleSheet *sheet ) const {
  return sheet->indent() + this->name_ + ": " + this->value_ + ";";
}


StyleSheet::Keyframe::Keyframe( StringList&& values, NodeList&& declarations )
    :   values_(values)
    ,   declarations_(declarations)
{}

std::string StyleSheet::Keyframe::to_string(StyleSheet *sheet) const {
    std::string s;
    for ( auto& val : this->values_ ) {
        if ( !s.empty() ) s += ", ";
        s += val;
    }

    s += "{\n";
    sheet->indent(1);
    s += sheet->to_string(this->declarations_, "\n");
    sheet->indent(-1);
    s += "\n";
    s += sheet->indent() + "}\n";
    
    return s;
}


StyleSheet::Keyframes::Keyframes( const std::string& name, const std::string& vendor
                                , NodeList&& keyframes )
    :   RuleSet( "keyframes", name, std::forward<NodeList>(keyframes), vendor )
{} 


std::string StyleSheet::Keyframes::to_string( StyleSheet *sheet ) const {
    std::string s = "@" + this->vendor_ + this->tag_ + " " + this->name_ + " {\n";
    sheet->indent(1);
    s += sheet->to_string(this->rules_, "\n");
    sheet->indent(-1);
    s += '}';

    return s;
}

StyleSheet::Rule::Rule( StringList&& sel, NodeList&& decls )
    :   selectors_(sel)
    ,   declarations_(decls)
{}


std::string StyleSheet::Rule::to_string(StyleSheet *sheet) const {
    if ( this->selectors_.empty() || this->declarations_.empty()) 
        return "";
    
    auto indent = sheet->indent();
    auto selector_decorator = sheet->selector_decorator_;
    std::string s;
    for ( const auto& sel : this->selectors_ ) {
      if (!s.empty()) s += ",\n";
      s += indent + (selector_decorator ? selector_decorator(sel) : sel );
    }

    s += " {\n";
    sheet->indent(1);
    s += sheet->to_string(this->declarations_, "\n");
    sheet->indent(-1);

    s += "\n" + sheet->indent() + '}';
    return s;
}


StyleSheet::Page::Page( StringList&& sel, NodeList&& decls )
    :   Rule( std::forward<StringList>(sel), std::forward<NodeList>(decls) )
{}


std::string StyleSheet::Page::to_string( StyleSheet *sheet ) const {
    std::string s;
    for (const auto& sel: selectors_) {
      if (!s.empty()) s += ", ";
      s += sel;
    }
    if (!s.empty()) s += " ";
    
    std::string r = "@page" + s + "{\n";
    sheet->indent(1);
    r += sheet->to_string(declarations_, "\n");
    sheet->indent(-1);
    r += "\n}";
    
    return r; 
}
 

StyleSheet::Parser::Parser( const std::string& css )
    :   pos_(0)
    ,   css_(css)
{}

long StyleSheet::Parser::length() const {
  return this->css_.length() > pos_? css_.length() - pos_ : 0;
}


char StyleSheet::Parser::char_at( const int i ) const {
  return this->css_[this->pos_ + i];
}

NodeList StyleSheet::Parser::rules() {
    NodeList _rules;
    this->whitespace();
    this->comments(_rules);

    NodePtr node;
    while ( this->length() > 0  && this->char_at(0) != '}'
         && ( (node = this->atrule()) || (node = this->rule()) )
    ) {
      this->_rules.push_back(node);
      this->comments(_rules);
    }

  return _rules;
}

std::pair< bool, std::smatch > StyleSheet::Parser::search( const std::regex& re ) { 
    std::smatch m;
    return this->search(re, m);
}


std::pair< bool, std::smatch > StyleSheet::Parser::search( const std::regex& re, std::smatch& m ) {
    typename std::string::const_iterator first 
                  = this->css_.begin() + this->pos_
                    , last = this->css_.end()
          ;
    bool found = std::regex_search( first, last, m, re );
    if ( found ) {
      const std::string& s = m[0];
      this->pos_ += s.length();
    }

    std::smatch m = std::regex_match( s, re );

    return { found, m };
}

void StyleSheet::Parser::error(const std::string& msg) {
    std::cerr << msg << std::endl;
}

bool StyleSheet::Parser::whitespace() {
    static const std::regex _RE_ = RE(R"raw(^\s*)raw");
    return search(_RE_);
}


bool StyleSheet::Parser::open() {
    static const std::regex _RE_ = RE(R"raw(^\{\s*)raw");
    return search(_RE_);
}


bool StyleSheet::Parser::close() {
   static const std::regex _RE_ = RE(R"raw(^\})raw");
   return search(_RE_);
}

std::vector< std::string > StyleSheet::Parser::split( const std::string& s, char delim ) {
    std::vector<std::string> result;
    std::istringstream buf(s);
    for( std::string token; std::getline(buf, token, ','); ) { result.push_back(token); }
    return result;
}

NodeList StyleSheet::Parser::comments( NodeList& rules ) {
    return this->comments(&rules);
}


NodeList StyleSheet::Parser::comments(NodeList *_rules ) {
    NodeList r;
    NodeList& rules = this->_rules ? *this->_rules : r;

    NodePtr c;
    while ((c = this->comment())) {
        rules.push_back(c);
    }
    return rules;
}

NodePtr StyleSheet::Parser::comment() {
    if ( this->char_at(0) != '/' || this->char_at(1) != '*' )
        return nullptr;
      
    size_t i = 2;
    while ( i+1 < length() 
         && ( this->char_at(i) != '*' || this->char_at(i+1) != '/')
    ) { ++i; }

    if ( i+1 >= this->length() )
        return nullptr;

    i += 2;
    std::string s = this->css_.substr(2 + pos_, i - 2 - 2);
    pos_ += i;

    return P(std::make_shared<Comment>(s));
}

StringList StyleSheet::Parser::selector() {
    static const std::regex _RE_ = StyleSheet::Parser::RE(R"raw(^([^\{]+))raw");
    std::smatch m;
    bool found = this->search(_RE_, m);
    if (!found) return {};

    /* @fix Remove all comments from selectors
      * http://ostermiller.org/findcomment.html */
    std::string s = this->trim(m[0]);
    s = std::regex_replace( s, StyleSheet::Parser::RE(R"raw(\/\*([^*]|[\r\n]|(\*+([^*/]|[\r\n])))*\*\/+/g")
                          , std::string("")
        );
    s = std::regex_replace(s, StyleSheet::Parser::RE(R"raw(\s*,\s*)raw"), std::string(","));

    return this->split(s, ',');
}
    
NodePtr StyleSheet::Parser::declaration() {
    // prop
    std::smatch mp; 
    static const std::regex _RE0_ = StyleSheet::Parser::RE(R"raw(^(\*?[-#/\*\w]+(\[[0-9a-z_-]+\])?)\s*)raw");
    bool found =  this->search(_RE0_, mp);
    if ( !found ) return nullptr;
    
    std::string prop = this->trim(mp[0]);
    std::regex_replace( prop, this->commentre_, std::string("") );

    // :
    static const std::regex _RE1_ = StyleSheet::Parser::RE(R"raw(^:\s*)raw");
    found = this->search(_RE1_);
    if ( !found ) { this->error("property missing ':'"); return nullptr; }

    // val
    std::smatch mv;
    static const std::regex _RE2_ = StyleSheet::Parser::RE(R"raw(^((?:'(?:\\'|.)*?'|\"(?:\\\"|.)*?\"|\([^\)]*?\)|[^\};])+))raw");
    found = this->search(_RE2_, mv);
    if ( !found ) { this->error("property missing value"); return nullptr; }

    std::string val = this->trim(mv[0]);
    std::regex_replace(val, this->commentre_, std::string(""));

    NodePtr n = this->P(std::make_shared<Declaration>(prop, val));

    // ;
    static const std::regex _RE3_ = StyleSheet::Parser::RE(R"raw(^[;\s]*)raw");
    this->search(_RE3_);
    return n;
}


NodeList StyleSheet::Parser::declarations(bool braced = true) {
    NodeList decls;

    if ( braced && !this->open() ) { this->error("missing '{'"); return {}; }
    this->comments(decls);

    // declarations
    NodePtr decl;
    while ( (decl = this->declaration()) ) {
      decls.push_back(decl);
      this->comments(decls);
    }

    if ( braced && !this->close() ) { this->error("missing '}'"); return {}; }

    return decls;
}

NodePtr keyframe() {
    StringList vals;
    
    while (true) {
      std::smatch m; 
      bool found =  this->search(StyleSheet::Parser::RE(R"raw(^((\d+\.\d+|\.\d+|\d+)%?|[a-z]+)\s*)raw"), m);
      if (found) {
        vals.push_back(m[1]);
      } else break;
      this->search(StyleSheet::Parser::RE(R"raw(^,\s*)raw"));
    }

    if ( vals.empty())  return nullptr;

    return this->P(std::make_shared<Keyframe>(std::move(vals), this->declarations()));
}

NodePtr atkeyframes() {
    std::smatch m;
    bool found = this->search(StyleSheet::Parser::RE(R"raw(^@([-\w]+)?keyframes *)raw"), m);
    if ( !found ) return nullptr;
    auto vendor = this->trim(m[1]);

    // identifier
    std::smatch mi;
    found = this->search(StyleSheet::Parser::RE(R"raw(^([-\w]+)\s*)raw"), mi);
    if ( !found ) { this->error("@keyframes missing name"); return nullptr; }
    auto name = mi[1];

    if ( !this->open() ) { this->error("@keyframes missing '{'"); return nullptr; }

    NodePtr frame;
    auto frames = this->comments();
    while ( (frame = this->keyframe()) ) {
      frames.push_back(frame);
      this->concat(frames, this->comments());
    }

    if ( !this->close() ) { this->error("@keyframes missing '}'"); return nullptr; }

    return this->P(std::make_shared<Keyframes>(name, vendor, std::move(frames)));
}
  
NodePtr atsupports() {
    std::smatch m;
    bool found = this->search(StyleSheet::Parser::RE(R"raw(^@supports *([^{]+))raw"), m);

    if ( !found ) return nullptr;
    auto supports = this->trim(m[1]);

    if ( !this->open() ) { this->error("@supports missing '{'"); return nullptr; }

    auto style = this->comments();
    this->concat(style, this->rules());

    if ( !this->close() ) { this->error("@supports missing '}'"); return nullptr; }

    return this->P(std::make_shared<Supports>(supports, std::move(style)));
}
  
NodePtr athost() {
    bool found = this->search(StyleSheet::Parser::RE(R"raw(^@host *)raw"));

    if ( !found ) return nullptr;
    if ( !this->open() ) { this->error("@host missing '{'"); return nullptr; }

    auto style = this->comments();
    this->concat(style, this->rules());

    if ( !this->close() ) { this->error("@host missing '}'"); return nullptr; }

    return this->P(std::make_shared<Host>(std::move(style)));
}

NodePtr StyleSheet::Parser::atmedia() {
    std::smatch m;
    bool found = this->search(StyleSheet::Parser::RE(R"raw(^@media *([^{]+))raw"), m);

    if ( !found ) return nullptr;
    auto media = this->trim(m[1]);

    if ( !this->open() ) { this->error("@media missing '{'"); return nullptr; }

    auto style = this->comments();
    this->concat(style, this->rules());

    if ( !this->close() ) { this->error("@media missing '}'"); return nullptr; }

    return this->P(std::make_shared<Media>(media, std::move(style)));
}

NodePtr StyleSheet::Parser::atpage() {
    bool found = this->search(StyleSheet::Parser::RE(R"raw(^@page *)raw"));
    if ( !found ) return nullptr;

    auto sel = this->selector();

    if ( !this->open() ) { this->error("@page missing '{'"); return nullptr; }
    auto decls = this->comments();

    // declarations
    NodePtr decl;
    while ( (decl = this->declaration()) ) {
      decls.push_back(decl);
      this->concat( decls, this->comments() );
    }

    if ( !this->close() ) { this->error("@page missing '}'"); return nullptr; }

    return this->P(std::make_shared<Page>(std::move(sel), std::move(decls)));
}

NodePtr StyleSheet::Parser::atdocument() {
    std::smatch m;
    bool found = this->search(RE(R"raw(^@([-\w]+)?document *([^{]+))raw"), m);
    if (!found) return nullptr;

    auto vendor = this->trim(m[1]);
    auto doc = this->trim(m[2]);

    if ( !this->open() ) { this->error("@document missing '{'"); return nullptr; }

    auto style = this->comments();
    this->concat(style, this->rules());

    if ( !this->close() ) { this->error("@document missing '}'"); return nullptr; }

    return this->P(std::make_shared<Document>(doc, vendor, std::move(style)));
}
  

NodePtr StyleSheet::Parser::atimport() { return this->_atrule<Import>("import"); }
NodePtr StyleSheet::Parser::atcharset() { return this->_atrule<Charset>("charset"); }
NodePtr StyleSheet::Parser::atnamespace() { return this->_atrule<Namespace>("namespace"); }

NodePtr atrule() {
    if ( this->char_at(0) != '@' ) return nullptr;

    auto  p = this->atkeyframes();
    if (p) return p; else p = this->atmedia();
    if (p) return p; else p = this->atsupports();
    if (p) return p; else p = this->atimport();
    if (p) return p; else p = this->atcharset();
    if (p) return p; else p = this->atnamespace();
    if (p) return p; else p = this->atdocument();
    if (p) return p; else p = this->atpage();
    if (p) return p; else p = this->athost();
    return nullptr;
}

NodePtr rule() {
    auto sel = this->selector();
    if ( sel.empty() ) { this->error("selector missing"); return nullptr; }

    this->comments();
    return this->P(std::make_shared<Rule>(std::move(sel), this->declarations()));
}

int parse( const std::string& css ) { 
    Parser p(css);
    this->rules_ = p.rules();
    return this->rules_.size();
}

NodeList parse_style(const std::string& style) {
    Parser p(style);
    return p.declarations();
}

} // namespace CSS
