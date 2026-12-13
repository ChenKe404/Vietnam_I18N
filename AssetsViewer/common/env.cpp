#include "env.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace env {
namespace {

bool readAll(const sview &path, sstr *text, sstr *error)
{
    std::ifstream file(fs::u8path(path), std::ios::binary);
    if (!file) {
        if (error)
            *error = "无法打开 " + sstr(path);
        return false;
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    if (!file && !file.eof()) {
        if (error)
            *error = "读取中断 " + sstr(path);
        return false;
    }
    *text = buffer.str();
    return true;
}

sstr unquote(const sstr &token)
{
    if (token.size() >= 2 && token.front() == '"' && token.back() == '"')
        return token.substr(1, token.size() - 2);
    return token;
}

std::vector<sstr> tokensOf(const sstr &line)
{
    std::vector<sstr> tokens;
    sstr current;
    bool quoted = false;
    for (char ch : line) {
        if (ch == '"') {
            current.push_back(ch);
            if (quoted) {
                tokens.push_back(current);
                current.clear();
                quoted = false;
            } else {
                quoted = true;
            }
            continue;
        }
        if (!quoted && std::isspace(static_cast<unsigned char>(ch))) {
            if (!current.empty()) {
                tokens.push_back(current);
                current.clear();
            }
            continue;
        }
        if (ch != '\r')
            current.push_back(ch);
    }
    if (!current.empty())
        tokens.push_back(current);
    return tokens;
}

bool readFloat(const sstr &token, f32 *value)
{
    char *end = nullptr;
    *value = std::strtof(token.c_str(), &end);
    return end != token.c_str();
}

bool readInt(const sstr &token, i32 *value)
{
    char *end = nullptr;
    *value = static_cast<i32>(std::strtol(token.c_str(), &end, 10));
    return end != token.c_str();
}

}

sstr baseModel(const sview &model)
{
    sstr name(model);
    while (!name.empty() && std::isdigit(static_cast<unsigned char>(name.back())))
        name.pop_back();
    return name;
}

u32 nameHash(const sview &name)
{
    // Vietnam.exe 0x52D1F7。ASCII 大写折成小写，逐比特送入抽头 0、1、21、31。
    u32 state = 1;
    for (unsigned char byte : name) {
        if (byte >= 'A' && byte <= 'Z')
            byte = static_cast<unsigned char>(byte + 0x20);
        for (int bit = 0; bit < 8; ++bit) {
            const u32 input = (byte >> bit) & 1u;
            const u32 feedback = input ^ (state & 1u) ^ ((state >> 1) & 1u) ^ ((state >> 21) & 1u) ^ ((state >> 31) & 1u);
            state = (state << 1) | feedback;
        }
    }
    return state;
}

sstr hashStem(const sview &name)
{
    char stem[16] = {};
    std::snprintf(stem, sizeof(stem), "%08X", nameHash(name));
    return stem;
}

bool parseEnvi(const sstr &line, instance *item)
{
    const std::vector<sstr> tokens = tokensOf(line);
    // Vietnam 150：ENVI flags a lod "instance" variant "model" "texture" x y z rx ry rz sx sy sz
    // GlobalStorm 209 在 lod 后多一个 0，贴图后再多一个贴图槽。
    int lodIndex = 3;
    int nameIndex = 4;
    int modelIndex = 6;
    int positionIndex = 8;
    if (tokens.size() >= 18) {
        f32 probe = 0.f;
        if (!readFloat(tokens[8], &probe) && readFloat(tokens[10], &probe)) {
            lodIndex = 4;
            nameIndex = 5;
            modelIndex = 7;
            positionIndex = 10;
        }
    }
    if (static_cast<int>(tokens.size()) < positionIndex + 8)
        return false;
    readInt(tokens[lodIndex], &item->lod);
    item->name = unquote(tokens[nameIndex]);
    item->model = unquote(tokens[modelIndex]);
    readFloat(tokens[positionIndex], &item->position.x);
    readFloat(tokens[positionIndex + 1], &item->position.y);
    readFloat(tokens[positionIndex + 2], &item->position.z);
    readFloat(tokens[positionIndex + 3], &item->rotation.x);
    readFloat(tokens[positionIndex + 4], &item->rotation.y);
    readFloat(tokens[positionIndex + 5], &item->rotation.z);
    readFloat(tokens[positionIndex + 6], &item->scale.x);
    readFloat(tokens[positionIndex + 7], &item->scale.y);
    if (static_cast<int>(tokens.size()) > positionIndex + 8)
        readFloat(tokens[positionIndex + 8], &item->scale.z);
    return !item->model.empty();
}

void takeInstances(const sstr &text, file *loaded)
{
    std::istringstream lines(text);
    sstr line;
    while (std::getline(lines, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.rfind("ENVI ", 0) != 0)
            continue;
        instance item;
        if (parseEnvi(line, &item))
            loaded->instances.push_back(std::move(item));
    }
}

sstr fileStem(const sstr &path)
{
    const auto slash = path.find_last_of("/\\");
    sstr name = slash == sstr::npos ? path : path.substr(slash + 1);
    const auto dot = name.find_last_of('.');
    if (dot != sstr::npos)
        name.resize(dot);
    return name;
}

fs::path hashedText(const fs::path &directory, const sstr &fileName)
{
    const sstr leaf = fileStem(fileName);
    const auto dot = fileName.find_last_of('.');
    if (leaf.empty() || dot == sstr::npos)
        return {};
    sstr ext = fileName.substr(dot);
    for (char &ch : ext)
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    const fs::path hashed = directory / fs::u8path(hashStem(leaf + ext) + ".txt");
    if (fs::exists(hashed))
        return hashed;
    return {};
}

bool loadSplit(const fs::path &envPath, const sstr &text, file *loaded, sstr *error)
{
    std::istringstream lines(text);
    sstr line;
    bool inSplit = false;
    const fs::path directory = envPath.parent_path();
    while (std::getline(lines, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (!inSplit) {
            inSplit = line == "SPLIT";
            continue;
        }
        if (line.empty() || line.front() != '"')
            break;
        const sstr quoted = unquote(line);
        const fs::path named = directory / fs::u8path(fileStem(quoted) + fs::u8path(quoted).extension().u8string());
        fs::path part = fs::exists(named) ? named : hashedText(directory, quoted);
        if (part.empty())
            continue;
        sstr partText;
        if (!readAll(part.u8string(), &partText, error))
            return false;
        takeInstances(partText, loaded);
    }
    return true;
}

bool file::load(const sview &filePath, sstr *error)
{
    sstr text;
    if (!readAll(filePath, &text, error))
        return false;

    file loaded;
    loaded.path = sstr(filePath);
    std::istringstream lines(text);
    sstr line;
    bool sawHeader = false;
    while (std::getline(lines, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.rfind("Version ", 0) == 0) {
            i32 version = 0;
            if (readInt(line.substr(8), &version))
                loaded.version = version;
            sawHeader = true;
            break;
        }
    }
    if (!sawHeader) {
        if (error)
            *error = "不是环境文件 " + sstr(filePath);
        return false;
    }
    takeInstances(text, &loaded);
    if (loaded.instances.empty() && !loadSplit(fs::u8path(filePath), text, &loaded, error))
        return false;
    if (loaded.instances.empty()) {
        if (error)
            *error = "环境文件没有 ENVI 实例";
        return false;
    }
    *this = std::move(loaded);
    return true;
}

void file::clear()
{
    path.clear();
    version = 0;
    instances.clear();
}

}
