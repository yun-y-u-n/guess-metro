// 将北上广深的地铁站 JSON 数据转换为 data.js 的格式
// 输入：beijing.txt / shanghai.txt / guangzhou.txt / shenzhen.txt
// 输出：converted.txt（可直接粘贴进 data.js 的 varcityData={...} 中）
#include <bits/stdc++.h>
using namespace std;

string readFile(const string& path) {
    ifstream in(path, ios::binary);
    if (!in) { cerr << "cannot open " << path << "\n"; exit(1); }
    stringstream ss; ss << in.rdbuf();
    string s = ss.str();
    if (s.size() >= 3 && (unsigned char)s[0] == 0xEF && (unsigned char)s[1] == 0xBB && (unsigned char)s[2] == 0xBF)
        s.erase(0, 3);
    return s;
}

// 从一段扁平的 JSON 对象里取出某个 key 的值（字符串或数字均可）
string getVal(const string& obj, const string& key) {
    string k = "\"" + key + "\"";
    size_t p = obj.find(k);
    if (p == string::npos) return "";
    p += k.size();
    while (p < obj.size() && (obj[p] == ' ' || obj[p] == ':' || obj[p] == '\t' || obj[p] == '\r' || obj[p] == '\n')) p++;
    if (p >= obj.size()) return "";
    if (obj[p] == '"') {
        size_t st = p + 1;
        size_t en = obj.find('"', st);
        return obj.substr(st, en - st);
    }
    size_t st = p;
    while (p < obj.size() && obj[p] != ',' && obj[p] != '}') p++;
    string v = obj.substr(st, p - st);
    while (!v.empty() && (v.back() == ' ' || v.back() == '\t' || v.back() == '\r' || v.back() == '\n')) v.pop_back();
    return v;
}

// 用大括号配对，把文本里所有 {...} 对象提取出来
vector<string> extractObjects(const string& raw) {
    vector<string> res;
    size_t n = raw.size(), i = 0;
    while (i < n) {
        if (raw[i] == '{') {
            size_t start = i;
            int depth = 0; bool instr = false;
            for (; i < n; i++) {
                char ch = raw[i];
                if (instr) {
                    if (ch == '\\') i++;
                    else if (ch == '"') instr = false;
                } else if (ch == '"') instr = true;
                else if (ch == '{') depth++;
                else if (ch == '}') { if (--depth == 0) { i++; break; } }
            }
            res.push_back(raw.substr(start, i - start));
        } else i++;
    }
    return res;
}

// 按给定分隔符切分，忽略空串
vector<string> split(const string& s, const string& delims) {
    vector<string> out;
    size_t i = 0;
    while (i < s.size()) {
        size_t j = s.find_first_of(delims, i);
        string part;
        if (j == string::npos) { part = s.substr(i); i = s.size(); }
        else { part = s.substr(i, j - i); i = j + 1; }
        if (!part.empty()) out.push_back(part);
    }
    return out;
}

struct Station {
    long long srcId;
    string name;
    vector<string> lines;      // 线路名（按逗号拆开）
    vector<string> districts;  // 行政区名（按 , 或 / 拆开）
    int year;
    vector<long long> neighborSrc; // 原始相邻站 id
};

int leadingNum(const string& s) {
    int i = 0;
    while (i < (int)s.size() && isdigit((unsigned char)s[i])) i++;
    return i == 0 ? -1 : stoi(s.substr(0, i));
}

// 线路自然排序：纯数字编号线路在前（按数字），其余按名称
bool lineCmp(const string& a, const string& b) {
    int na = leadingNum(a), nb = leadingNum(b);
    bool ad = na >= 0, bd = nb >= 0;
    if (ad && bd) { if (na != nb) return na < nb; return a < b; }
    if (ad != bd) return ad;
    return a < b;
}

// 输出到 data.js 时对单引号做转义（正常站名不含单引号，属防御）
string q(const string& s) {
    string t;
    for (char ch : s) { if (ch == '\'') t += "\\'"; else t += ch; }
    return t;
}

// "猜铁" 的 UTF-8 字节（用 \x 转义，避免源码编码影响输出）
const string TITLE_PREFIX = "\xE7\x8C\x9C\xE9\x93\x81";

void convertCity(const string& file, const string& ckey, ofstream& out) {
    string raw = readFile(file);

    // 兼容 {"success":true,"data":[...]} 包一层，以及直接 {...},{...} 的情况
    size_t dp = raw.find("\"data\":[");
    string region;
    if (dp != string::npos) {
        size_t start = dp + string("\"data\":[").size();
        size_t end = raw.rfind(']');
        region = raw.substr(start, end - start);
    } else {
        region = raw;
    }

    vector<Station> stations;
    unordered_map<long long, int> srcToNew;
    string cityName;

    for (auto& obj : extractObjects(region)) {
        if (obj.find("\"name\"") == string::npos) continue; // 非站点对象
        Station st;
        st.name = getVal(obj, "name");
        st.srcId = stoll(getVal(obj, "id"));
        if (cityName.empty()) cityName = getVal(obj, "city"); // 城市名直接从数据里读，保证 UTF-8
        st.year = stoi(getVal(obj, "year"));
        st.lines = split(getVal(obj, "line"), ",");
        st.districts = split(getVal(obj, "district"), ",/");
        for (auto& x : split(getVal(obj, "nearStation"), ",")) st.neighborSrc.push_back(stoll(x));
        stations.push_back(st);
    }

    set<string> lineSet, distrSet;
    for (auto& st : stations) {
        for (auto& l : st.lines) lineSet.insert(l);
        for (auto& d : st.districts) distrSet.insert(d);
    }
    vector<string> lines(lineSet.begin(), lineSet.end());
    sort(lines.begin(), lines.end(), lineCmp);
    vector<string> distrs(distrSet.begin(), distrSet.end());
    sort(distrs.begin(), distrs.end());

    unordered_map<string, int> lineId, distrId;
    for (int i = 0; i < (int)lines.size(); i++) lineId[lines[i]] = i + 1;
    for (int i = 0; i < (int)distrs.size(); i++) distrId[distrs[i]] = i + 1;

    // 建立 原始id -> 新id 的映射（按文件顺序编号 1..N）
    for (int k = 0; k < (int)stations.size(); k++) srcToNew[stations[k].srcId] = k + 1;

    out << ckey << ":{\n";
    out << "name:'" << cityName << "',title:'" << TITLE_PREFIX << cityName << "',maxAttempts:4,\n";

    out << "districts:{";
    for (int i = 0; i < (int)distrs.size(); i++) {
        if (i) out << ",";
        out << (i + 1) << ":'" << q(distrs[i]) << "'";
    }
    out << "},\n";

    out << "lines:{";
    for (int i = 0; i < (int)lines.size(); i++) {
        if (i) out << ",";
        out << (i + 1) << ":'" << q(lines[i]) << "'";
    }
    out << "},\n";

    out << "stations:[";
    int skipped = 0;
    for (int k = 0; k < (int)stations.size(); k++) {
        Station& st = stations[k];
        if (k) out << "\n";
        out << "{id:" << (k + 1) << ",name:'" << q(st.name) << "',lines:[";
        for (int i = 0; i < (int)st.lines.size(); i++) { if (i) out << ","; out << lineId[st.lines[i]]; }
        out << "],district:[";
        for (int i = 0; i < (int)st.districts.size(); i++) { if (i) out << ","; out << distrId[st.districts[i]]; }
        out << "],time:" << st.year << ",neighbors:[";
        bool first = true;
        set<long long> seen;
        for (auto& nb : st.neighborSrc) {
            auto it = srcToNew.find(nb);
            if (it == srcToNew.end()) { skipped++; continue; }
            int nid = it->second;
            if (seen.count(nid)) continue;
            seen.insert(nid);
            if (!first) out << ",";
            first = false;
            out << nid;
        }
        out << "]},";
    }
    out << "\n]\n},\n";

    cerr << ckey << ": stations=" << stations.size()
         << " lines=" << lines.size()
         << " districts=" << distrs.size()
         << " skippedNeighbors=" << skipped << "\n";
}

int main() {
    ofstream out("converted.txt", ios::binary);
    convertCity("beijing.txt", "beijing", out);
    convertCity("shanghai.txt", "shanghai", out);
    convertCity("guangzhou.txt", "guangzhou", out);
    convertCity("shenzhen.txt", "shenzhen", out);
    out.close();
    cerr << "written to converted.txt\n";
    return 0;
}