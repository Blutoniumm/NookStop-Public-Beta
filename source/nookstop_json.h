// NookStop bounded JSON reader for catalogue imports.
// Original NookStop implementation; no third-party JSON parser is included.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace nook_json {
struct Value {
    enum Kind { Null, Boolean, Number, String, Array, Object } kind = Null;
    bool boolean = false;
    double number = 0.0;
    std::string string;
    std::vector<Value> elements;
    std::vector<std::string> keys;
    const Value* member(const char* name) const {
        if (kind != Object) return nullptr;
        for (size_t n=0; n<keys.size(); ++n) if (keys[n] == name) return &elements[n];
        return nullptr;
    }
    std::string stringMember(const char* name) const {
        const Value* v=member(name);
        return v && v->kind==String ? v->string : std::string();
    }
};

class Parser {
public:
    explicit Parser(const std::string& input) : input_(input) {}
    bool parse(Value& result) {
        position_=0; nodes_=0;
        if (!readValue(result,0)) return false;
        skipSpace();
        return position_==input_.size();
    }
private:
    const std::string& input_;
    size_t position_=0;
    unsigned nodes_=0;
    void skipSpace() { while(position_<input_.size()) { char c=input_[position_]; if(c!=' '&&c!='\n'&&c!='\r'&&c!='\t') break; ++position_; } }
    bool consume(char c) { if(position_>=input_.size()||input_[position_]!=c)return false; ++position_; return true; }
    static void appendUtf8(std::string& out,uint32_t cp) {
        if(cp<=0x7f) out.push_back((char)cp);
        else if(cp<=0x7ff) { out.push_back((char)(0xc0|(cp>>6))); out.push_back((char)(0x80|(cp&63))); }
        else if(cp<=0xffff) { out.push_back((char)(0xe0|(cp>>12))); out.push_back((char)(0x80|((cp>>6)&63))); out.push_back((char)(0x80|(cp&63))); }
        else { out.push_back((char)(0xf0|(cp>>18))); out.push_back((char)(0x80|((cp>>12)&63))); out.push_back((char)(0x80|((cp>>6)&63))); out.push_back((char)(0x80|(cp&63))); }
    }
    bool hexUnit(uint32_t& value) {
        if(input_.size()-position_<4)return false;
        value=0;
        for(unsigned n=0;n<4;n++) { char c=input_[position_++]; unsigned d;
            if(c>='0'&&c<='9')d=(unsigned)(c-'0');
            else if(c>='a'&&c<='f')d=(unsigned)(c-'a'+10);
            else if(c>='A'&&c<='F')d=(unsigned)(c-'A'+10);
            else return false;
            value=(value<<4)|d;
        }
        return true;
    }
    bool readString(std::string& out) {
        if(!consume('"'))return false;
        while(position_<input_.size()) {
            unsigned char c=(unsigned char)input_[position_++];
            if(c=='"')return true;
            if(c<0x20)return false;
            if(c!='\\') { out.push_back((char)c); continue; }
            if(position_>=input_.size())return false;
            char e=input_[position_++];
            switch(e) {
                case '"': out.push_back('"'); break; case '\\': out.push_back('\\'); break; case '/': out.push_back('/'); break;
                case 'b': out.push_back('\b'); break; case 'f': out.push_back('\f'); break; case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break; case 't': out.push_back('\t'); break;
                case 'u': { uint32_t cp=0;if(!hexUnit(cp))return false;
                    if(cp>=0xd800&&cp<=0xdbff) { uint32_t low=0; if(input_.size()-position_<2||input_[position_]!='\\'||input_[position_+1]!='u')return false; position_+=2; if(!hexUnit(low)||low<0xdc00||low>0xdfff)return false; cp=0x10000+((cp-0xd800)<<10)+(low-0xdc00); }
                    else if(cp>=0xdc00&&cp<=0xdfff)return false;
                    if(cp) appendUtf8(out,cp);
                    break; }
                default:return false;
            }
        }
        return false;
    }
    bool readNumber(double& number) {
        size_t start=position_;
        if(position_<input_.size()&&input_[position_]=='-')++position_;
        if(position_>=input_.size())return false;
        if(input_[position_]=='0') { ++position_; if(position_<input_.size()&&input_[position_]>='0'&&input_[position_]<='9')return false; }
        else { if(input_[position_]<'1'||input_[position_]>'9')return false; while(position_<input_.size()&&input_[position_]>='0'&&input_[position_]<='9')++position_; }
        if(position_<input_.size()&&input_[position_]=='.') { ++position_; size_t digits=position_; while(position_<input_.size()&&input_[position_]>='0'&&input_[position_]<='9')++position_; if(position_==digits)return false; }
        if(position_<input_.size()&&(input_[position_]=='e'||input_[position_]=='E')) { ++position_; if(position_<input_.size()&&(input_[position_]=='+'||input_[position_]=='-'))++position_; size_t digits=position_; while(position_<input_.size()&&input_[position_]>='0'&&input_[position_]<='9')++position_; if(position_==digits)return false; }
        if(position_-start>32)return false;
        std::string token=input_.substr(start,position_-start); char* end=nullptr; number=strtod(token.c_str(),&end);
        return end&&*end=='\0'&&std::isfinite(number);
    }
    bool readValue(Value& out,unsigned depth) {
        if(depth>24||++nodes_>20000)return false;
        skipSpace(); if(position_>=input_.size())return false;
        char c=input_[position_];
        if(c=='"') { out.kind=Value::String; return readString(out.string); }
        if(c=='t'&&input_.compare(position_,4,"true")==0) { position_+=4;out.kind=Value::Boolean;out.boolean=true;return true; }
        if(c=='f'&&input_.compare(position_,5,"false")==0) { position_+=5;out.kind=Value::Boolean;out.boolean=false;return true; }
        if(c=='n'&&input_.compare(position_,4,"null")==0) { position_+=4;out.kind=Value::Null;return true; }
        if(c=='['||c=='{') {
            bool object=c=='{'; ++position_;out.kind=object?Value::Object:Value::Array;skipSpace();char close=object?'}':']';
            if(consume(close))return true;
            for(;;) {
                if(object) { std::string key;skipSpace();if(!readString(key))return false;for(const auto& old:out.keys)if(old==key)return false;skipSpace();if(!consume(':'))return false;out.keys.push_back(key); }
                out.elements.emplace_back();if(!readValue(out.elements.back(),depth+1))return false;skipSpace();if(consume(close))return true;if(!consume(','))return false;
            }
        }
        if(c=='-'||(c>='0'&&c<='9')) { out.kind=Value::Number;return readNumber(out.number); }
        return false;
    }
};
} // namespace nook_json
