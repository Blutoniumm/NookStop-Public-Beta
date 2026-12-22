// NookStop catalogue import and share-link decoder.
// Original NookStop implementation using the catalogue.ac public data format.
#pragma once
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>
#include "nookstop_json.h"
#include "catalogue_ac_data.h"

namespace nook_catalogue {
static const size_t TEXT_MAX=2u*1024u*1024u, LIST_MAX=200, ITEMS_MAX=2000;
struct Item { uint16_t id; uint32_t qty; };
struct List { std::string name; std::vector<Item> items; };
struct Stats { unsigned variants=0, recipes=0, nonItems=0, unknown=0; };
enum Result { OK, NOT_LIST, BAD, EMPTY, TOO_BIG };

inline bool decimal(const std::string& s,size_t begin,size_t end,unsigned& value) {
    if(begin>=end||end-begin>6) return false;
    value=0;
    for(size_t i=begin;i<end;i++){if(s[i]<'0'||s[i]>'9')return false;value=value*10u+(unsigned)(s[i]-'0');}
    return true;
}
inline int base64Digit(char c) {
    if(c>='A'&&c<='Z') return c-'A';
    if(c>='a'&&c<='z') return c-'a'+26;
    if(c>='0'&&c<='9') return c-'0'+52;
    if(c=='+'||c==' ') return 62;
    if(c=='/') return 63;
    return -1;
}
inline bool decodeBase64(const std::string& encoded,std::string& decoded) {
    uint32_t accumulator=0;unsigned available=0;
    for(char c:encoded){if(c=='=')break;int digit=base64Digit(c);if(digit<0)return false;accumulator=(accumulator<<6)|(unsigned)digit;available+=6;if(available>=8){available-=8;decoded.push_back((char)((accumulator>>available)&255));}}
    return true;
}
inline bool decodePackedItems(const std::string& encoded,std::string& decoded) {
    static const char alphabet[]="0123456789:;acdr";
    for(char c:encoded){int v=base64Digit(c);if(v<0)return false;for(int bit=5;bit>=0;--bit){unsigned nibble=((unsigned)v>>(unsigned)bit)&1u; // bits are accumulated below in groups of four
            decoded.push_back((char)('0'+nibble));}}
    std::string bits;bits.swap(decoded);
    for(size_t p=0;p+4<=bits.size();p+=4){unsigned n=(unsigned)(bits[p]-'0')*8u+(unsigned)(bits[p+1]-'0')*4u+(unsigned)(bits[p+2]-'0')*2u+(unsigned)(bits[p+3]-'0');if(n>=sizeof(alphabet)-1)return false;decoded.push_back(alphabet[n]);}
    if(!decoded.empty()&&decoded.back()==';')decoded.pop_back();
    return true;
}
inline std::string decodeUrlComponent(const std::string& value) {
    std::string out;out.reserve(value.size());
    for(size_t p=0;p<value.size();++p){if(value[p]=='%'&&p+2<value.size()){auto hex=[](char c)->int{if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;if(c>='A'&&c<='F')return c-'A'+10;return -1;};int a=hex(value[p+1]),b=hex(value[p+2]);if(a>=0&&b>=0){out.push_back((char)(a*16+b));p+=2;continue;}}out.push_back(value[p]);}
    return out;
}
inline bool parsePositiveQuantity(const nook_json::Value& value,double& quantity) {
    if(value.kind==nook_json::Value::Number){quantity=value.number;return true;}
    if(value.kind==nook_json::Value::Array&&value.elements.size()==2&&value.elements[1].kind==nook_json::Value::Number){quantity=value.elements[1].number;return true;}
    return false;
}
class Reader {
public:
    Reader(std::function<bool(uint16_t)> valid,Stats& stats):valid_(valid),stats_(stats){readVariantTable();}
    Result read(const std::string& input,std::vector<List>& lists) {
        lists.clear();stats_=Stats();if(input.size()>TEXT_MAX)return TOO_BIG;
        size_t first=0;while(first<input.size()&&std::isspace((unsigned char)input[first]))++first;
        if(first<input.size()&&input[first]=='{') { nook_json::Value root;nook_json::Parser parser(input);if(!parser.parse(root)||root.kind!=nook_json::Value::Object)return BAD;
            const nook_json::Value* many=root.member("lists");
            if(many){if(many->kind!=nook_json::Value::Array)return BAD;for(const auto& entry:many->elements){List list;if(readJsonList(entry,list)&&!list.items.empty()&&lists.size()<LIST_MAX)lists.push_back(std::move(list));}}
            else if(root.member("items")){List list;if(!readJsonList(root,list))return BAD;if(!list.items.empty())lists.push_back(std::move(list));}
            else return NOT_LIST;
        } else {List list;if(!readShareLink(input,list))return NOT_LIST;if(!list.items.empty())lists.push_back(std::move(list));}
        makeNamesUnique(lists);return lists.empty()?EMPTY:OK;
    }
private:
    std::function<bool(uint16_t)> valid_;Stats& stats_;
    std::map<unsigned,std::vector<uint16_t>> clothing_;
    void readVariantTable(){const char* cursor=NOOKSTOP_CATALOGUE_AC_DATA;while(*cursor){const char* end=std::strchr(cursor,'\n');size_t length=end?(size_t)(end-cursor):std::strlen(cursor);std::string row(cursor,length);cursor=end?end+1:cursor+length;if(row.size()<3||row[0]!='c')continue;size_t split=row.find(' ');unsigned group=0;if(split==std::string::npos||!decimal(row,1,split,group))continue;std::vector<uint16_t> ids;size_t p=split+1;while(p<row.size()){while(p<row.size()&&row[p]==' ')++p;if(p==row.size())break;size_t q=row.find(' ',p);if(q==std::string::npos)q=row.size();if(q-p!=4)break;std::string token=row.substr(p,4);char* tail=nullptr;unsigned long id=std::strtoul(token.c_str(),&tail,16);if(!tail||*tail||id>65535)break;ids.push_back((uint16_t)id);p=q;}if(!ids.empty())clothing_[group]=std::move(ids);}}
    bool resolveItem(const std::string& key,uint16_t& id){size_t dash=key.find('-');std::string stem=key.substr(0,dash);unsigned variant=0;if(dash!=std::string::npos&&!decimal(key,dash+1,key.size(),variant)){++stats_.unknown;return false;}unsigned numeric=0;
        if(decimal(stem,0,stem.size(),numeric)){if(numeric>65535||!valid_((uint16_t)numeric)){++stats_.unknown;return false;}if(variant)++stats_.variants;id=(uint16_t)numeric;return true;}
        if(stem.size()>1&&stem[0]=='c'&&decimal(stem,1,stem.size(),numeric)){auto found=clothing_.find(numeric);unsigned choice=dash==std::string::npos?0:variant;if(found==clothing_.end()||choice>=found->second.size()||!valid_(found->second[choice])){++stats_.unknown;return false;}id=found->second[choice];return true;}
        if(stem.size()>1&&stem[0]=='d'&&decimal(stem,1,stem.size(),numeric)){++stats_.recipes;return false;}
        ++stats_.nonItems;return false;
    }
    void appendItem(List& list,const std::string& key,double requested){uint16_t id=0;if(!resolveItem(key,id))return;uint32_t quantity=(requested>=1.0&&requested<100000.0)?(uint32_t)requested:1u;for(auto& item:list.items)if(item.id==id){item.qty=std::min(99999u,item.qty+quantity);return;}if(list.items.size()<ITEMS_MAX)list.items.push_back({id,quantity});}
    bool readJsonList(const nook_json::Value& source,List& list){if(source.kind!=nook_json::Value::Object)return false;list.name=source.stringMember("name");const nook_json::Value* items=source.member("items");if(!items||items->kind!=nook_json::Value::Object)return false;for(size_t n=0;n<items->keys.size();n++){double quantity=1.0;if(parsePositiveQuantity(items->elements[n],quantity))appendItem(list,items->keys[n],quantity);}return true;}
    bool readShareLink(const std::string& input,List& list){if(input.find("catalogue.ac")==std::string::npos)return false;size_t query=input.find('?');if(query==std::string::npos)return false;size_t stop=query;while(stop<input.size()&&!std::isspace((unsigned char)input[stop]))++stop;std::string params=input.substr(query+1,stop-query-1),packed;size_t p=0;while(p<=params.size()){size_t q=params.find_first_of(";&",p);if(q==std::string::npos)q=params.size();if(params.compare(p,2,"l=")==0)packed=params.substr(p+2,q-p-2);if(q==params.size())break;p=q+1;}packed=decodeUrlComponent(packed);size_t separator=packed.find('-');if(packed.empty()||separator==std::string::npos||packed.size()>TEXT_MAX)return false;std::string encodedName,entries;if(!decodeBase64(packed.substr(0,separator),encodedName)||!decodePackedItems(packed.substr(separator+1),entries))return false;list.name=encodedName;
        size_t start=0;while(start<entries.size()){size_t finish=entries.find(';',start);if(finish==std::string::npos)finish=entries.size();std::string record=entries.substr(start,finish-start);start=finish+1;if(record.empty())continue;size_t firstColon=record.find(':');std::string key=record.substr(0,firstColon);if(key.compare(0,2,"rr")==0||key.compare(0,2,"dd")==0){++stats_.nonItems;continue;}size_t suffix=key.rfind('a');if(suffix!=std::string::npos&&suffix>1)key=key.substr(0,suffix)+"-"+key.substr(suffix+1);double quantity=1.0;if(firstColon!=std::string::npos){size_t second=record.find(':',firstColon+1);std::string raw=record.substr(second==std::string::npos?firstColon+1:second+1,(second==std::string::npos?std::string::npos:std::string::npos));char* tail=nullptr;double parsed=std::strtod(raw.c_str(),&tail);if(tail&&tail!=raw.c_str()&&*tail=='\0')quantity=parsed;}
            appendItem(list,key,quantity);
        }
        return true;
    }
    static void makeNamesUnique(std::vector<List>& lists){std::map<std::string,unsigned> counts;for(size_t i=0;i<lists.size();i++){std::string name;for(unsigned char c:lists[i].name)if(c>=0x20)name.push_back((char)c);if(name.size()>60){size_t cut=60;while(cut>0&&((unsigned char)name[cut]&0xc0)==0x80)--cut;name.resize(cut);}if(name.empty())name="List "+std::to_string(i+1);unsigned number=++counts[name];if(number>1){std::string suffix=" ("+std::to_string(number)+")";size_t max=60-suffix.size();if(name.size()>max){size_t cut=max;while(cut>0&&((unsigned char)name[cut]&0xc0)==0x80)--cut;name.resize(cut);}name+=suffix;}lists[i].name=name;}}
};
inline Result readText(const std::string& text,std::function<bool(uint16_t)> valid,std::vector<List>& lists,Stats& stats){Reader reader(valid,stats);return reader.read(text,lists);}
} // namespace nook_catalogue
