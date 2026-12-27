#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace x3d {
enum class Kind { End, Identifier, Number, String, LBrace, RBrace, LParen, RParen, LBracket, RBracket, Comma, Equal, Semicolon, Dot, Minus, Unknown };
struct Token { Kind kind; std::string text; int line, column; };
struct Diagnostic { int line, column; std::string message; };

class Lexer {
    const std::string& src; size_t pos=0; int line=1, col=1;
    char peek(size_t n=0) const { return pos+n<src.size()?src[pos+n]:'\0'; }
    char take(){ char c=peek(); if(c){++pos; if(c=='\n'){++line;col=1;}else ++col;} return c; }
    void ws(){ for(;;){ while(std::isspace((unsigned char)peek())) take(); if(peek()=='#'){while(peek() && peek()!='\n')take();continue;} if(peek()=='/'&&peek(1)=='/'){while(peek()&&peek()!='\n')take();continue;} break;} }
public:
    explicit Lexer(const std::string& s):src(s){}
    Token next(){
        ws(); int l=line,c=col; char ch=peek(); if(!ch)return{Kind::End,"",l,c};
        auto one=[&](Kind k){std::string t(1,take());return Token{k,t,l,c};};
        switch(ch){
        case '{':return one(Kind::LBrace); case '}':return one(Kind::RBrace);
        case '(':return one(Kind::LParen); case ')':return one(Kind::RParen);
        case '[':return one(Kind::LBracket); case ']':return one(Kind::RBracket);
        case ',':return one(Kind::Comma); case '=':return one(Kind::Equal);
        case ';':return one(Kind::Semicolon); case '.':if(!std::isdigit((unsigned char)peek(1)))return one(Kind::Dot);break;
        case '-':return one(Kind::Minus);
        case '"':{
            take();std::string s;
            while(peek()&&peek()!='"'){
                if(peek()=='\\'){take();char e=take();switch(e){case 'n':s+='\n';break;case 't':s+='\t';break;case '"':s+='"';break;case '\\':s+='\\';break;default:s+=e;break;}}
                else s+=take();
            }
            if(peek()=='"')take();else return{Kind::Unknown,"unterminated string",l,c};
            return{Kind::String,s,l,c};
        }}
        if(std::isdigit((unsigned char)ch)||(ch=='.'&&std::isdigit((unsigned char)peek(1)))){
            std::string n;
            while(std::isdigit((unsigned char)peek())||peek()=='.'||peek()=='e'||peek()=='E'||peek()=='+'||peek()=='-'){
                if((peek()=='+'||peek()=='-')&&n.size()&&n.back()!='e'&&n.back()!='E')break;
                n+=take();
            }
            return{Kind::Number,n,l,c};
        }
        if(std::isalpha((unsigned char)ch)||ch=='_'){
            std::string id;while(std::isalnum((unsigned char)peek())||peek()=='_'||peek()=='-')id+=take();
            return{Kind::Identifier,id,l,c};
        }
        return one(Kind::Unknown);
    }
};
struct Value { enum Type{Atom,Call,Tuple} type=Atom; std::string text; std::vector<Value> args; std::vector<std::string> argNames; int line=1,col=1; };
struct Statement { std::string name,label; bool assignment=false; Value value; std::vector<Statement> children; int line=1,col=1; };
struct Document { std::string version; std::vector<Statement> statements; };

class Parser {
    Lexer lex; Token t; std::vector<Diagnostic> errors;
    void advance(){t=lex.next();}
    bool accept(Kind k){if(t.kind==k){advance();return true;}return false;}
    bool expect(Kind k,const std::string& what){if(accept(k))return true;error("Ожидалось "+what+", получено "+describe());return false;}
    std::string describe()const{return t.kind==Kind::End?"конец файла":"'"+t.text+"'";}
    void error(std::string m){errors.push_back({t.line,t.column,std::move(m)});}
    bool nameToken()const{return t.kind==Kind::Identifier||t.kind==Kind::String;}
    Value parseValueTail(Value v){
        while(t.kind==Kind::Dot){advance();if(t.kind!=Kind::Identifier){error("После '.' ожидалась часть имени");break;}v.text+="."+t.text;advance();}
        if(t.kind==Kind::LParen){
            v.type=Value::Call;advance();
            if(t.kind!=Kind::RParen){
                for(;;){
                    if(t.kind==Kind::Identifier){
                        Token first=t;advance();
                        if(accept(Kind::Equal)){
                            v.argNames.push_back(first.text);
                            v.args.push_back(parseValue());
                        }else{
                            Value arg;arg.text=first.text;arg.line=first.line;arg.col=first.column;
                            v.argNames.emplace_back();
                            v.args.push_back(parseValueTail(std::move(arg)));
                        }
                    }else{
                        v.argNames.emplace_back();
                        v.args.push_back(parseValue());
                    }
                    if(!accept(Kind::Comma))break;
                }
            }
            expect(Kind::RParen,")");
        }
        return v;
    }
    Value parseValue(){
        Value v;v.line=t.line;v.col=t.column;
        if(t.kind==Kind::Minus){
            advance();
            if(t.kind==Kind::Number){v.text="-"+t.text;advance();if(t.kind==Kind::Identifier){v.text+=t.text;advance();}return parseValueTail(std::move(v));}
            error("После '-' ожидалось число");return v;
        }
        if(t.kind==Kind::Number||t.kind==Kind::String||t.kind==Kind::Identifier){
            v.text=t.text;advance();
            if(t.kind==Kind::Identifier&&!v.text.empty()&&std::isdigit((unsigned char)v.text[0])){v.text+=t.text;advance();}
            return parseValueTail(std::move(v));
        }
        if(t.kind==Kind::LParen||t.kind==Kind::LBracket){
            Kind close=t.kind==Kind::LParen?Kind::RParen:Kind::RBracket;v.type=Value::Tuple;advance();
            if(t.kind!=close){for(;;){v.args.push_back(parseValue());v.argNames.emplace_back();if(!accept(Kind::Comma))break;}}
            expect(close,close==Kind::RParen?")":"]");return v;
        }
        error("Ожидалось значение");if(t.kind!=Kind::End)advance();return v;
    }
    void recover(){while(t.kind!=Kind::End&&t.kind!=Kind::Semicolon&&t.kind!=Kind::RBrace)advance();accept(Kind::Semicolon);}
    std::vector<Statement> parseBlock(){
        std::vector<Statement> out;if(!expect(Kind::LBrace,"'{'"))return out;
        while(t.kind!=Kind::End&&t.kind!=Kind::RBrace){
            Statement s;s.line=t.line;s.col=t.column;
            if(t.kind!=Kind::Identifier){error("Ожидалось имя свойства или блока");recover();continue;}
            s.name=t.text;advance();
            if(accept(Kind::Equal)){s.assignment=true;s.value=parseValue();if(!expect(Kind::Semicolon,"';'"))recover();}
            else{
                if(nameToken()&&t.kind!=Kind::LBrace){s.label=t.text;advance();}
                if(t.kind==Kind::LBrace)s.children=parseBlock();
                else{error("Ожидалось '{' или '=' после '"+s.name+"'");recover();}
            }
            out.push_back(std::move(s));if(errors.size()>100)break;
        }
        expect(Kind::RBrace,"'}'");return out;
    }
public:
    explicit Parser(const std::string&s):lex(s){advance();}
    Document parse(){
        Document d;
        if(t.kind!=Kind::Identifier||t.text!="x3d"){error("Первая директива должна быть 'x3d'");return d;}
        advance();if(t.kind!=Kind::Number){error("После x3d ожидается номер версии");return d;}
        d.version=t.text;advance();expect(Kind::Semicolon,"';'");
        while(t.kind!=Kind::End){
            if(t.kind!=Kind::Identifier){error("На верхнем уровне ожидалось объявление world");recover();continue;}
            Statement s;s.name=t.text;s.line=t.line;s.col=t.column;advance();
            if(nameToken()){s.label=t.text;advance();}
            if(t.kind==Kind::LBrace)s.children=parseBlock();else{error("Ожидался блок '{...}'");recover();}
            d.statements.push_back(std::move(s));
        }
        return d;
    }
    const std::vector<Diagnostic>& diagnostics()const{return errors;}
};
static void validateBlock(const std::vector<Statement>& ss,std::vector<Diagnostic>& ds){
    std::vector<std::string> fields;
    for(const auto&s:ss){
        if(s.assignment){
            if(std::find(fields.begin(),fields.end(),s.name)!=fields.end())ds.push_back({s.line,s.col,"Повторное свойство '"+s.name+"'"});
            else fields.push_back(s.name);
        }
        if(!s.children.empty())validateBlock(s.children,ds);
    }
}
static bool validate(const Document& d,std::vector<Diagnostic>& ds){
    if(d.version!="0.1")ds.push_back({1,5,"Поддерживается версия языка 0.1; обнаружена "+d.version});
    int worlds=0;
    for(const auto&s:d.statements){if(s.name=="world")++worlds;else ds.push_back({s.line,s.col,"На верхнем уровне разрешён только блок world"});validateBlock(s.children,ds);}
    if(worlds!=1)ds.push_back({1,1,"Файл должен содержать ровно один блок world"});
    return ds.empty();
}
static void jsonString(std::ostream& out,const std::string& value){
    out<<'"';
    for(unsigned char c:value){
        switch(c){case '"':out<<"\\\"";break;case '\\':out<<"\\\\";break;case '\n':out<<"\\n";break;case '\r':out<<"\\r";break;case '\t':out<<"\\t";break;
        default:if(c<0x20){const char* h="0123456789abcdef";out<<"\\u00"<<h[c>>4]<<h[c&15];}else out<<static_cast<char>(c);}
    }
    out<<'"';
}
static void writeValueJson(std::ostream& out,const Value& v){
    const char* kind=v.type==Value::Call?"call":v.type==Value::Tuple?"tuple":"atom";
    out<<"{\"kind\":\""<<kind<<"\"";
    if(v.type==Value::Call){out<<",\"name\":";jsonString(out,v.text);}
    else if(v.type==Value::Atom){out<<",\"text\":";jsonString(out,v.text);}
    out<<",\"args\":[";
    for(size_t i=0;i<v.args.size();++i){
        if(i)out<<',';
        out<<"{\"name\":";
        jsonString(out,i<v.argNames.size()?v.argNames[i]:std::string{});
        out<<",\"value\":";
        writeValueJson(out,v.args[i]);
        out<<'}';
    }
    out<<"]}";
}
static void writeStatementsJson(std::ostream& out,const std::vector<Statement>& statements){
    out<<'[';
    for(size_t i=0;i<statements.size();++i){
        if(i)out<<',';
        const auto& s=statements[i];
        if(s.assignment){
            out<<"{\"kind\":\"property\",\"name\":";jsonString(out,s.name);
            out<<",\"value\":";writeValueJson(out,s.value);out<<'}';
        }else{
            out<<"{\"kind\":\"block\",\"name\":";jsonString(out,s.name);
            out<<",\"label\":";jsonString(out,s.label);
            out<<",\"children\":";writeStatementsJson(out,s.children);out<<'}';
        }
    }
    out<<']';
}
static bool writeXir(const std::string& path,const Document& d){
    std::ofstream out(path,std::ios::binary);
    if(!out)return false;
    out<<"{\n  \"format\": \"XIR\",\n  \"format_version\": 1,\n  \"source_version\": ";
    jsonString(out,d.version);
    out<<",\n  \"worlds\": ";
    writeStatementsJson(out,d.statements);
    out<<"\n}\n";
    return static_cast<bool>(out);
}
static std::string readFile(const std::string&p){std::ifstream f(p,std::ios::binary);if(!f)return{};std::ostringstream s;s<<f.rdbuf();return s.str();}
}
int main(int argc,char**argv){
    using namespace x3d;
    if(argc<2){std::cout<<"X3D Compiler 0.2\nUsage: x3dc <scene.x3dscene> [--validate] [--emit-xir output.xir]\n";return 2;}
    std::string path=argv[1],emitPath;
    for(int i=2;i<argc;++i){
        std::string arg=argv[i];
        if(arg=="--validate")continue;
        if(arg=="--emit-xir"&&i+1<argc){emitPath=argv[++i];continue;}
        std::cerr<<"error: unknown or incomplete option: "<<arg<<"\n";return 2;
    }
    std::string src=readFile(path);
    if(src.empty()){std::cerr<<"error: cannot read file or file is empty: "<<path<<"\n";return 2;}
    Parser p(src);Document d=p.parse();std::vector<Diagnostic> ds=p.diagnostics();if(ds.empty())validate(d,ds);
    for(const auto&e:ds)std::cerr<<path<<":"<<e.line<<":"<<e.column<<": error: "<<e.message<<"\n";
    if(!ds.empty()){std::cerr<<"X3D validation failed: "<<ds.size()<<" error(s)\n";return 1;}
    if(!emitPath.empty()&&!writeXir(emitPath,d)){std::cerr<<"error: cannot write XIR output: "<<emitPath<<"\n";return 2;}
    std::cout<<"X3D validation passed\nVersion: "<<d.version<<"\nWorld blocks: "<<d.statements.size()<<"\n";
    if(!emitPath.empty())std::cout<<"XIR written: "<<emitPath<<"\n";
    else std::cout<<"Scene syntax tree built successfully.\n";
    return 0;
}
