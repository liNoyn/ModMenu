#include "ModMenu/App.h"
#include "ModMenu/I18n.h"
#include <algorithm>
#include <cstring>
#include <cctype>
#include <fstream>
#include <set>
#include <sstream>

namespace be {
HMODULE module{};
std::string utf8(std::wstring_view value) {
    if(value.empty()) return {};
    int count=WideCharToMultiByte(CP_UTF8,0,value.data(),int(value.size()),nullptr,0,nullptr,nullptr);
    std::string result(count,'\0');
    WideCharToMultiByte(CP_UTF8,0,value.data(),int(value.size()),result.data(),count,nullptr,nullptr);
    return result;
}
std::wstring wide(std::string_view value) {
    if(value.empty()) return {};
    int count=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,value.data(),int(value.size()),nullptr,0);
    std::wstring result(count,L'\0');
    MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,value.data(),int(value.size()),result.data(),count);
    return result;
}
fs::path directory() {
#ifdef BE_PREVIEW
    wchar_t preview[32768]{};
    if(GetEnvironmentVariableW(L"MODMENU_PREVIEW_ROOT",preview,32768))return preview;
#endif
    std::wstring path(32768,L'\0');
    auto count=GetModuleFileNameW(module,path.data(),DWORD(path.size()));
    if(!count || count>=path.size()) return fs::current_path();
    path.resize(count); return fs::path(path).parent_path();
}
std::string readFile(fs::path const& path) {
    std::error_code ec;
    auto size=fs::file_size(path,ec);
    if(ec || size>2*1024*1024) return {};
    std::ifstream file(path,std::ios::binary);
    std::string text=file ? std::string(std::istreambuf_iterator<char>(file),{}) : std::string{};
    if(text.starts_with("\xEF\xBB\xBF")) text.erase(0,3);   // files saved by Notepad or PowerShell
    return text;
}
bool contained(fs::path const& base, fs::path const& child) {
    std::error_code ec;
    auto b=fs::weakly_canonical(base,ec); if(ec) return false;
    auto c=fs::weakly_canonical(child,ec); if(ec) return false;
    auto bi=b.begin(),ci=c.begin();
    for(;bi!=b.end();++bi,++ci) if(ci==c.end() || _wcsicmp(bi->c_str(),ci->c_str())!=0) return false;
    return true;
}
bool writeFile(fs::path const& path, std::string const& text, std::string& error) {
    fs::path temp=path;
    temp+=L".be-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64());
    HANDLE file=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE) { error=i18n::tr("保存用ファイルを作成できません。"); return false; }
    DWORD written{};
    bool ok=WriteFile(file,text.data(),DWORD(text.size()),&written,nullptr) && written==text.size() && FlushFileBuffers(file);
    CloseHandle(file);
    if(ok) ok=MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
    if(!ok) { DeleteFileW(temp.c_str()); error=i18n::tr("保存できませんでした。元の設定は保持されています。"); }
    return ok;
}
namespace {
Json parse(std::string const& text) { return Json::parse(text,nullptr,false,true); }
std::string string(Json const& object,char const* key,std::string fallback={}) {
    auto it=object.find(key); return it!=object.end() && it->is_string() ? it->get<std::string>() : fallback;
}
// A plain string, or {"ja_JP": ..., "en_US": ...} picked for the display language.
std::string localized(Json const& object,char const* key,std::string fallback={}) {
    auto it=object.find(key);
    if(it==object.end())return fallback;
    if(it->is_string())return it->get<std::string>();
    if(!it->is_object())return fallback;
    auto locale=i18n::locale();
    for(auto const& k:{locale,locale.substr(0,2),std::string("en_US"),std::string("en"),std::string("ja_JP"),std::string("zh_CN")})
        if(auto v=it->find(k);v!=it->end() && v->is_string())return v->get<std::string>();
    for(auto const& v:*it)if(v.is_string())return v.get<std::string>();
    return fallback;
}
bool boolean(Json const& j,char const* key,bool fallback) { auto i=j.find(key);return i!=j.end() && i->is_boolean()?i->get<bool>():fallback; }
std::vector<std::string> names(Json const& value) {
    std::vector<std::string> out;
    if(value.is_string())out.push_back(value.get<std::string>());
    else if(value.is_array())for(auto const& e:value) {
        std::string name=e.is_string()?e.get<std::string>():e.is_object()?string(e,"name"):"";
        if(!name.empty())out.push_back(name);
    }
    return out;
}
std::string joined(std::vector<std::string> const& values) {
    std::string out;for(auto const& v:values){if(!out.empty())out+=", ";out+=v;}return out;
}
std::string githubTooth(std::string url) {
    auto key=lower(url);
    for(auto prefix:{"https://","http://"})if(key.starts_with(prefix)){url.erase(0,std::strlen(prefix));key.erase(0,std::strlen(prefix));}
    if(!key.starts_with("github.com/"))return {};
    while(!url.empty() && url.back()=='/')url.pop_back();
    if(url.ends_with(".git"))url.resize(url.size()-4);
    // Keep only github.com/owner/repo.
    auto first=url.find('/',11);if(first==std::string::npos)return {};
    auto second=url.find('/',first+1);if(second!=std::string::npos)url.resize(second);
    return url;
}
// Well-known mods whose manifests carry no ModMenu metadata of their own.
struct Known { char const* name; char const* tooth; char const* description; bool library; bool sameMinor; char const* icon; };
constexpr Known known[]={
    {"LeviLamina","github.com/LiteLDev/LeviLamina","A lightweight, modular and versatile mod loader for Minecraft Bedrock Edition.",true,true,
     // The organisation avatar: the official leaf on its opaque background (the
     // bundled icon.png and the LeviMC logo are transparent). ModMenuBE shows the same.
     "https://avatars.githubusercontent.com/LiteLDev?s=256"},
};
void configPaths(Mod& mod) {
    auto add=[&](fs::path p) {
        std::error_code ec;
        if(contained(mod.folder,p) && fs::is_regular_file(p,ec) && !ec && _wcsicmp(p.extension().c_str(),L".json")==0) mod.configs.push_back(std::move(p));
    };
    if(mod.configDisabled) return;
    if(mod.configFiles.is_array()) for(auto const& entry:mod.configFiles) {
        if(entry.is_object()) add(mod.folder/wide(string(entry,"path")));
        else if(entry.is_string()) add(mod.folder/wide(entry.get<std::string>()));
    }
    if(mod.configs.empty()) {
        std::error_code ec;
        auto root=mod.folder/L"config";
        if(fs::is_directory(root,ec)) {
            for(fs::recursive_directory_iterator it(root,fs::directory_options::skip_permission_denied,ec),end;!ec && it!=end;it.increment(ec)) {
                if(it.depth()>2) { it.disable_recursion_pending(); continue; }
                if(mod.configs.size()>=32) break;
                add(it->path());
            }
        }
        for(auto const& name:{L"config.json",L"settings.json"}) add(mod.folder/name);
    }
    std::sort(mod.configs.begin(),mod.configs.end());
    mod.configs.erase(std::unique(mod.configs.begin(),mod.configs.end()),mod.configs.end());
}
struct Version { std::vector<long long> core; std::vector<std::string> pre; };
Version parseVersion(std::string text) {
    Version v;
    auto digit=text.find_first_of("0123456789");
    if(digit==std::string::npos)return v;
    text.erase(0,digit);
    if(auto plus=text.find('+');plus!=std::string::npos)text.resize(plus);
    std::string pre;
    if(auto dash=text.find_first_of("-_ ");dash!=std::string::npos){pre=text.substr(dash+1);text.resize(dash);}
    std::stringstream core(text);std::string part;
    while(std::getline(core,part,'.')) {
        long long n=0;std::size_t i=0;
        while(i<part.size() && std::isdigit((unsigned char)part[i]))n=n*10+(part[i++]-'0');
        v.core.push_back(n);
        if(i<part.size() && pre.empty())pre=part.substr(i);   // "1.2.3beta"
    }
    std::stringstream rest(pre);
    while(std::getline(rest,part,'.'))if(!part.empty())v.pre.push_back(lower(part));
    return v;
}
bool numeric(std::string const& s){return !s.empty() && std::all_of(s.begin(),s.end(),[](char c){return std::isdigit((unsigned char)c);});}
}
std::string lower(std::string text) { for(char& c:text) if((unsigned char)c<128) c=char(std::tolower((unsigned char)c)); return text; }
std::string dottedKey(std::string const& key) {
    if(key.empty() || key.front()!='/')return key;
    std::string out;
    for(std::size_t i=1;i<key.size();++i) {
        if(key[i]=='/'){out+='.';continue;}
        if(key[i]=='~' && i+1<key.size()){out+=key[i+1]=='1'?'/':'~';++i;continue;}
        out+=key[i];
    }
    return out;
}
Json* findKey(Json& root,std::string const& dotted) {
    Json* at=&root;
    if(dotted.empty())return at;
    std::size_t begin=0;
    while(begin<=dotted.size()) {
        auto end=dotted.find('.',begin);if(end==std::string::npos)end=dotted.size();
        auto part=dotted.substr(begin,end-begin);
        if(at->is_object()) {
            auto it=at->find(part);if(it==at->end())return nullptr;at=&*it;
        } else if(at->is_array() && numeric(part)) {
            auto index=std::stoull(part);if(index>=at->size())return nullptr;at=&(*at)[index];
        } else return nullptr;
        begin=end+1;
    }
    return at;
}
int compareVersions(std::string const& a,std::string const& b) {
    auto x=parseVersion(a),y=parseVersion(b);
    for(std::size_t i=0;i<std::max(x.core.size(),y.core.size());++i) {
        auto p=i<x.core.size()?x.core[i]:0,q=i<y.core.size()?y.core[i]:0;
        if(p!=q)return p<q?-1:1;
    }
    if(x.pre.empty() || y.pre.empty())return x.pre.empty()==y.pre.empty()?0:x.pre.empty()?1:-1;
    for(std::size_t i=0;i<std::min(x.pre.size(),y.pre.size());++i) {
        auto const& p=x.pre[i];auto const& q=y.pre[i];
        if(p==q)continue;
        bool np=numeric(p),nq=numeric(q);
        if(np && nq){auto m=std::stoll(p),n=std::stoll(q);if(m!=n)return m<n?-1:1;continue;}
        if(np!=nq)return np?-1:1;
        return p<q?-1:1;
    }
    return x.pre.size()==y.pre.size()?0:x.pre.size()<y.pre.size()?-1:1;
}
bool sameMinor(std::string const& a,std::string const& b) {
    auto x=parseVersion(a),y=parseVersion(b);
    x.core.resize(std::max<std::size_t>(x.core.size(),2));y.core.resize(std::max<std::size_t>(y.core.size(),2));
    return x.core[0]==y.core[0] && x.core[1]==y.core[1];
}
void applyMetadata(Mod& mod,Json const& data) {
    if(!data.is_object()) return;
    mod.metadata.merge_patch(data);
    mod.name=localized(data,"displayName",mod.name);
    mod.description=localized(data,"description",mod.description);
    mod.license=string(data,"license",mod.license);
    mod.parent=string(data,"parent",mod.parent);
    if(auto i=data.find("authors");i!=data.end()){auto list=names(*i);if(!list.empty())mod.author=joined(list);}
    if(auto i=data.find("contributors");i!=data.end())mod.contributors=names(*i);
    if(auto i=data.find("links");i!=data.end() && i->is_object())
        for(auto const& [key,value]:i->items()) if(value.is_string()) mod.links[key]=value.get<std::string>();
    for(auto key:{"website","homepage","source","issues"}) if(auto v=string(data,key);!v.empty()) mod.links[key]=v;
    if(auto i=data.find("badges");i!=data.end() && i->is_array())
        for(auto const& badge:*i) {
            if(badge=="library") mod.library=true;
            else if(badge=="deprecated") mod.deprecated=true;
            else if(badge=="client" && mod.platform.empty()) mod.platform="client";
        }
    if(auto icon=string(data,"icon");!icon.empty()) {
        auto p=mod.folder/fs::path(wide(icon));
        std::error_code ec;
        if(contained(mod.folder,p) && fs::is_regular_file(p,ec)) mod.icon=p;
    }
    if(auto lip=string(data,"lip");!lip.empty()) mod.tooth=lip.find('/')!=std::string::npos && !lower(lip).starts_with("github.com/") && lip.find('.')==std::string::npos?"github.com/"+lip:lip;
    if(auto i=data.find("update");i!=data.end()) {
        UpdateSource u;
        if(i->is_boolean() && !i->get<bool>()) u.kind=UpdateSource::Kind::None;
        else if(i->is_string()) {u.kind=UpdateSource::Kind::Url;u.target=i->get<std::string>();}
        else if(i->is_object()) {
            u.sameMinor=boolean(*i,"sameMinor",false);
            if(auto v=string(*i,"github");!v.empty()){u.kind=UpdateSource::Kind::GitHub;u.target=v;}
            else if(auto v=string(*i,"lip");!v.empty()){u.kind=UpdateSource::Kind::Lip;u.target=v;}
            else if(auto c=i->find("curseforge");c!=i->end() && (c->is_number_integer() || c->is_string())){u.kind=UpdateSource::Kind::CurseForge;u.target=c->is_string()?c->get<std::string>():std::to_string(c->get<std::int64_t>());}
            else if(auto v=string(*i,"url");!v.empty()){u.kind=UpdateSource::Kind::Url;u.target=v;}
        }
        if(u.kind!=UpdateSource::Kind::Auto || u.sameMinor) mod.update=u;
    }
    if(auto i=data.find("open");i!=data.end()) mod.open=i->is_object()?*i:i->is_string()?Json{{"hotkey",*i}}:Json();   // "Alt+M" is short for {"hotkey":"Alt+M"}
    if(auto i=data.find("commands");i!=data.end() && i->is_array()) {
        mod.commands.clear();
        for(auto const& entry:*i) {
            Command c;
            if(entry.is_string()) c.command=entry.get<std::string>();
            else if(entry.is_object()) {
                c.command=string(entry,"command");
                c.label=entry.contains("label")?entry["label"].dump():"";
                c.description=entry.contains("description")?entry["description"].dump():"";
            }
            while(!c.command.empty() && c.command.front()=='/')c.command.erase(0,1);
            if(!c.command.empty() && c.command.size()<512) mod.commands.push_back(std::move(c));
        }
    }
    if(auto i=data.find("config");i!=data.end()) {
        if(i->is_boolean() && !i->get<bool>()) {mod.configDisabled=true;mod.configFiles=Json();}
        else if(i->is_array()) {mod.configDisabled=false;mod.configFiles=*i;}
        else if(i->is_object() && i->contains("files") && (*i)["files"].is_array()) {mod.configDisabled=false;mod.configFiles=(*i)["files"];}
    }
}
void Preferences::load(fs::path const& path) {
    auto j=parse(readFile(path)); if(!j.is_object()) return;
    libraries=boolean(j,"showLibraries",libraries); disabled=boolean(j,"showDisabled",disabled); unloaded=boolean(j,"showUnloaded",unloaded);
    searchDescriptions=boolean(j,"searchDescriptions",searchDescriptions);badges=boolean(j,"showBadges",badges);extras=boolean(j,"showExtras",extras);reverse=boolean(j,"reverseSort",reverse);
    remember=boolean(j,"rememberSelection",remember);selected=string(j,"selected");
    updateFirst=boolean(j,"updatesFirst",updateFirst);
    language=i18n::normalize(string(j,"language","auto"));
    if(j.contains("fallbackKey") && j["fallbackKey"].is_number_integer()) {
        auto key=j["fallbackKey"].get<std::int64_t>();fallbackKey=key>=VK_F6 && key<=VK_F10?int(key):0;
    }
    if(fallbackKey<VK_F6 || fallbackKey>VK_F10)fallbackKey=0;
    if(j.contains("scale") && j["scale"].is_number()) scale=std::clamp(j["scale"].get<double>(),0.75,1.75);
    curseforgeKey=string(j,"curseforgeApiKey");
}
void Preferences::save(fs::path const& path) const {
    Json j={{"showLibraries",libraries},{"showDisabled",disabled},{"showUnloaded",unloaded},{"searchDescriptions",searchDescriptions},
        {"showBadges",badges},{"showExtras",extras},{"reverseSort",reverse},{"rememberSelection",remember},{"selected",remember?selected:""},{"scale",scale},{"updatesFirst",updateFirst},{"fallbackKey",fallbackKey},{"language",i18n::normalize(language)}};
    if(!curseforgeKey.empty())j["curseforgeApiKey"]=curseforgeKey;
    std::error_code ec;fs::create_directories(path.parent_path(),ec);std::string error;writeFile(path,j.dump(2),error);
}
std::vector<Mod> scan(fs::path const& mods,fs::path const& self) {
    std::vector<Mod> result; std::error_code ec;
    for(fs::directory_iterator it(mods,fs::directory_options::skip_permission_denied,ec),end;!ec && it!=end;it.increment(ec)) {
        try {
            if(!it->is_directory()) continue;
            Mod mod;mod.folder=it->path();mod.id=utf8(mod.folder.filename().wstring());
            mod.manifest=mod.folder/L"manifest.json";mod.enabled=fs::is_regular_file(mod.manifest);
            if(!mod.enabled) mod.manifest=mod.folder/L"manifest.json.close";
            if(!fs::is_regular_file(mod.manifest)) continue;
            auto j=parse(readFile(mod.manifest));if(!j.is_object())continue;
            mod.name=string(j,"name",mod.id);mod.manifestName=mod.name;mod.version=string(j,"version","?");mod.description=string(j,"description");mod.type=string(j,"type");
            mod.platform=string(j,"platform");
            if(auto d=j.find("dependencies");d!=j.end()) mod.dependencies=names(*d);
            mod.author=string(j,"author");
            if(mod.author.empty() && j.contains("authors")) mod.author=joined(names(j["authors"]));
            mod.self=fs::equivalent(mod.folder,self,ec);ec.clear();
            auto entry=mod.folder/wide(string(j,"entry"));
            mod.loaded=mod.self || (contained(mod.folder,entry) && GetModuleHandleW(entry.c_str()));
            mod.icon=mod.folder/L"icon.png";
            // Later sources win: manifest blocks, then a community adapter
            // shipped with this menu, then the mod's own modmenu.json.
            if(j.contains("extraInfo")) applyMetadata(mod,j["extraInfo"]);
            if(j.contains("modmenu")) applyMetadata(mod,j["modmenu"]);
            if(!mod.self) {
                auto adapter=self/L"adapters"/(wide(mod.manifestName)+L".json");
                if(contained(self/L"adapters",adapter)) applyMetadata(mod,parse(readFile(adapter)));
            }
            applyMetadata(mod,parse(readFile(mod.folder/L"modmenu.json")));
            if(!fs::is_regular_file(mod.icon,ec))for(auto const* candidate:{L"assets/icon.png",L"pack_icon.png",L"logo.png"}) {
                auto path=mod.folder/candidate;
                if(contained(mod.folder,path) && fs::is_regular_file(path,ec)){mod.icon=path;break;}
            }
            ec.clear();
            mod.iconIsLocal=fs::is_regular_file(mod.icon,ec);ec.clear();
            for(auto const& k:known) if(lower(mod.manifestName)==lower(k.name)) {
                if(mod.tooth.empty()) mod.tooth=k.tooth;
                if(k.icon && *k.icon){mod.iconUrl=k.icon;mod.iconIsLocal=false;}
                if(mod.description.empty()) mod.description=k.description;
                mod.library=mod.library || k.library;
                if(mod.update.kind==UpdateSource::Kind::Auto){mod.update.kind=UpdateSource::Kind::Lip;mod.update.target=k.tooth;mod.update.sameMinor=k.sameMinor;}
                mod.links.try_emplace("source",std::string("https://")+k.tooth);
            }
            if(mod.tooth.empty()) {
                if(mod.update.kind==UpdateSource::Kind::Lip) mod.tooth=mod.update.target;
                else if(mod.update.kind==UpdateSource::Kind::GitHub) mod.tooth="github.com/"+mod.update.target;
                else for(auto key:{"source","sources","repository","homepage"})
                    if(auto it=mod.links.find(key);it!=mod.links.end()) if(auto t=githubTooth(it->second);!t.empty()){mod.tooth=t;break;}
            }
            mod.library=mod.library || mod.id=="LeviLamina" || mod.id=="PreLoader";
            configPaths(mod);result.push_back(std::move(mod));
        } catch(...) { /* A broken manifest must not hide the rest of the catalog. */ }
        if(result.size()>=1024)break;
    }
    return result;
}
std::vector<std::size_t> filter(std::vector<Mod> const& mods,std::string query,Preferences const& prefs) {
    std::vector<std::size_t> indices;query=lower(std::move(query));
    for(std::size_t i=0;i<mods.size();++i) {
        auto const& mod=mods[i];
        if((!prefs.libraries && mod.library && !mod.self) || (!prefs.disabled && !mod.enabled) || (!prefs.unloaded && mod.enabled && !mod.loaded)) continue;
        auto text=lower(mod.name+" "+mod.id+" "+mod.author+" "+mod.type+" "+mod.platform+" "+
            (mod.type=="preload-native"?"PreLoader Preload":"LeviLamina")+" "+(mod.platform=="client"?"Client":"")+" "+
            (!mod.enabled?"Disabled 無効 ":"")+(mod.library?"Library ライブラリ ":"")+(prefs.searchDescriptions?" "+mod.description:""));
        std::istringstream words(query);std::string token;bool match=true;
        while(words>>token) if(text.find(token)==std::string::npos) {match=false;break;}
        if(match) indices.push_back(i);
    }
    std::stable_sort(indices.begin(),indices.end(),[&](auto a,auto b) {
        auto na=lower(mods[a].name),nb=lower(mods[b].name);
        return prefs.reverse?na>nb:na<nb;
    });
    return indices;
}
bool setEnabled(Mod const& mod,bool enabled,std::string& error) {
    if(mod.self) {error=i18n::tr("このメニューの無効化はランチャーから行ってください。");return false;}
    auto target=mod.folder/(enabled?L"manifest.json":L"manifest.json.close");
    if(!MoveFileExW(mod.manifest.c_str(),target.c_str(),0)) {error=i18n::tr("変更できません。同名ファイルやアクセス権を確認してください。");return false;}
    error=i18n::tr("変更しました。ゲームの再起動後に反映されます。");return true;
}
DependencyState dependencyState(std::vector<Mod> const& mods,std::string const& name) {
    auto key=lower(name);auto slash=key.find_last_of('/');auto tail=slash==std::string::npos?key:key.substr(slash+1);
    for(auto const& mod:mods)if(lower(mod.id)==key || lower(mod.name)==key || lower(mod.id)==tail || lower(mod.name)==tail)
        return mod.enabled?DependencyState::Enabled:DependencyState::Disabled;
    return DependencyState::Missing;
}
bool changeEnabled(Mod const& mod,bool desired,std::map<std::string,PendingChange>& pending,std::string& message) {
    if(mod.enabled==desired){message.clear();return true;}
    auto found=pending.find(mod.id);
    auto text=readFile(mod.manifest);
    if(found!=pending.end() && (found->second.desired!=mod.enabled || found->second.manifestText!=text)) {
        message=i18n::tr("外部でmanifestが変更されています。一覧とファイルを確認してください。");return false;
    }
    if(!setEnabled(mod,desired,message))return false;
    if(found==pending.end())pending.emplace(mod.id,PendingChange{mod,mod.enabled,desired,text});
    else if(found->second.original==desired)pending.erase(found);
    else found->second.desired=desired;
    return true;
}
bool undoChanges(std::map<std::string,PendingChange>& pending,std::string& message) {
    bool all=true;
    for(auto it=pending.begin();it!=pending.end();) {
        auto current=it->second.mod;current.enabled=it->second.desired;
        current.manifest=current.folder/(current.enabled?L"manifest.json":L"manifest.json.close");
        if(readFile(current.manifest)!=it->second.manifestText) {
            all=false;message=i18n::tr("外部でmanifestが変更されたMODは取り消しませんでした。");++it;continue;
        }
        if(!setEnabled(current,it->second.original,message)){all=false;++it;continue;}
        it=pending.erase(it);
    }
    message=all?i18n::tr("再起動待ちの変更を取り消しました。"):i18n::tr("外部変更などにより取り消せないMODが残っています。ファイルを確認してください。");
    return all;
}
std::vector<ConfigDocument> openConfigs(Mod const& mod) {
    std::vector<ConfigDocument> docs;
    for(auto const& path:mod.configs) {
        ConfigDocument d;d.path=path;d.original=readFile(path);d.draft=parse(d.original);
        if(d.draft.is_discarded())d.error=i18n::tr("JSONを読み取れません。ファイルを確認してください。");
        auto relative=lower(utf8(path.lexically_relative(mod.folder).generic_wstring()));
        if(mod.configFiles.is_array()) for(auto const& entry:mod.configFiles)
            if(entry.is_object() && lower(utf8(fs::path(wide(string(entry,"path"))).lexically_normal().generic_wstring()))==relative) {
                d.spec=entry;d.restartRequired=boolean(entry,"restartRequired",true);break;
            }
        docs.push_back(std::move(d));
    }
    return docs;
}
bool saveConfigs(std::vector<ConfigDocument>& docs,std::string& message) {
    for(auto const& d:docs) if(d.dirty && readFile(d.path)!=d.original) {message=i18n::tr("外部で設定が変更されています。読み直してから保存してください。");return false;}
    bool restart=false;
    for(auto& d:docs) if(d.dirty) {
        restart=restart || d.restartRequired;
        auto backup=d.path;backup+=L".bak";
        if(!CopyFileW(d.path.c_str(),backup.c_str(),FALSE)) {message=i18n::tr("設定のバックアップを作成できませんでした。");return false;}
        auto text=d.draft.dump(2)+"\n";
        if(!writeFile(d.path,text,message))return false;
        d.original=std::move(text);d.dirty=false;
    }
    message=restart?i18n::tr("保存しました。設定の反映にはゲームの再起動が必要な場合があります。"):i18n::tr("保存しました。");return true;
}
}
