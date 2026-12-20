#include "net/CoopProtocol.h"

#include <algorithm>
#include <string>

#include "json/document.h"
#include "json/stringbuffer.h"
#include "json/writer.h"

namespace sbire::net {
namespace {

constexpr std::size_t kMaxString = 1024;

void addString(rapidjson::Document& doc, const char* key, const std::string& value) {
    doc.AddMember(rapidjson::StringRef(key),
                  rapidjson::Value(value.data(), static_cast<rapidjson::SizeType>(value.size())),
                  doc.GetAllocator());
}

bool getString(const rapidjson::Value& object, const char* key, std::string& value) {
    const auto it = object.FindMember(key);
    if (it == object.MemberEnd() || !it->value.IsString() ||
        it->value.GetStringLength() > kMaxString) {
        return false;
    }
    value.assign(it->value.GetString(), it->value.GetStringLength());
    return value.find('\0') == std::string::npos;
}

bool getInt(const rapidjson::Value& object, const char* key, int& value) {
    const auto it = object.FindMember(key);
    if (it == object.MemberEnd() || !it->value.IsInt()) {
        return false;
    }
    value = it->value.GetInt();
    return true;
}

bool getBool(const rapidjson::Value& object, const char* key, bool& value) {
    const auto it = object.FindMember(key);
    if (it == object.MemberEnd() || !it->value.IsBool()) {
        return false;
    }
    value = it->value.GetBool();
    return true;
}

bool getUint(const rapidjson::Value& object, const char* key, std::uint32_t& value) {
    const auto it = object.FindMember(key);
    if (it == object.MemberEnd() || !it->value.IsUint()) {
        return false;
    }
    value = it->value.GetUint();
    return true;
}

bool validRole(int role) {
    return role >= -1 && role <= 1;
}

bool validActionKind(int kind) {
    return kind == static_cast<int>(coop::ActionKind::PlayCard) ||
           kind == static_cast<int>(coop::ActionKind::EndTurn);
}

}  // namespace

std::string encode(const Packet& packet) {
    rapidjson::Document doc;
    doc.SetObject();
    auto& allocator = doc.GetAllocator();

    doc.AddMember("type", static_cast<int>(packet.type), allocator);
    doc.AddMember("protocol", packet.protocol, allocator);
    doc.AddMember("seat", packet.seat, allocator);
    addString(doc, "name", packet.name);
    doc.AddMember("role", packet.role, allocator);
    doc.AddMember("ready", packet.ready, allocator);
    doc.AddMember("seed", packet.seed, allocator);
    doc.AddMember("seq", packet.seq, allocator);
    doc.AddMember("actionKind", packet.actionKind, allocator);
    doc.AddMember("handToken", packet.handToken, allocator);
    addString(doc, "targetId", packet.targetId);
    addString(doc, "hash", packet.hash);
    addString(doc, "text", packet.text);

    rapidjson::Value roles(rapidjson::kArrayType);
    rapidjson::Value names(rapidjson::kArrayType);
    rapidjson::Value readies(rapidjson::kArrayType);
    for (int i = 0; i < coop::kSeats; ++i) {
        roles.PushBack(packet.roles[i], allocator);
        names.PushBack(rapidjson::Value(packet.names[i].data(),
                                        static_cast<rapidjson::SizeType>(packet.names[i].size())),
                       allocator);
        readies.PushBack(packet.readies[i], allocator);
    }
    doc.AddMember("roles", roles, allocator);
    doc.AddMember("names", names, allocator);
    doc.AddMember("readies", readies, allocator);

    rapidjson::StringBuffer buffer;
    rapidjson::Writer<rapidjson::StringBuffer> writer(buffer);
    doc.Accept(writer);

    const std::uint32_t size = static_cast<std::uint32_t>(buffer.GetSize());
    std::string frame(4, '\0');
    frame[0] = static_cast<char>((size >> 24) & 0xFF);
    frame[1] = static_cast<char>((size >> 16) & 0xFF);
    frame[2] = static_cast<char>((size >> 8) & 0xFF);
    frame[3] = static_cast<char>(size & 0xFF);
    frame.append(buffer.GetString(), buffer.GetSize());
    return frame;
}

ReadStatus readPacket(std::string& buffer, Packet& packet) {
    if (buffer.size() < 4) {
        return ReadStatus::Incomplete;
    }
    const auto byte = [&buffer](std::size_t i) {
        return static_cast<std::uint32_t>(static_cast<unsigned char>(buffer[i]));
    };
    const std::uint32_t size = (byte(0) << 24) | (byte(1) << 16) | (byte(2) << 8) | byte(3);
    if (size == 0 || size > kMaxMessage) {
        return ReadStatus::Invalid;
    }
    if (buffer.size() < 4 + size) {
        return ReadStatus::Incomplete;
    }

    rapidjson::Document doc;
    doc.Parse(buffer.data() + 4, size);
    if (doc.HasParseError() || !doc.IsObject()) {
        return ReadStatus::Invalid;
    }

    Packet next;
    int type = 0;
    if (!getInt(doc, "type", type) || type < static_cast<int>(Message::Hello) ||
        type > static_cast<int>(Message::Leave) || !getInt(doc, "protocol", next.protocol) ||
        next.protocol != kProtocol || !getInt(doc, "seat", next.seat) || next.seat < -1 ||
        next.seat >= coop::kSeats || !getString(doc, "name", next.name) ||
        !getInt(doc, "role", next.role) || !validRole(next.role) ||
        !getBool(doc, "ready", next.ready) || !getUint(doc, "seed", next.seed) ||
        !getInt(doc, "seq", next.seq) || next.seq < 0 || !getInt(doc, "actionKind", next.actionKind) ||
        (next.actionKind != 0 && !validActionKind(next.actionKind)) ||
        !getInt(doc, "handToken", next.handToken) || !getString(doc, "targetId", next.targetId) ||
        !getString(doc, "hash", next.hash) || !getString(doc, "text", next.text)) {
        return ReadStatus::Invalid;
    }
    next.type = static_cast<Message>(type);

    const auto roles = doc.FindMember("roles");
    const auto names = doc.FindMember("names");
    const auto readies = doc.FindMember("readies");
    if (roles == doc.MemberEnd() || !roles->value.IsArray() ||
        roles->value.Size() != coop::kSeats || names == doc.MemberEnd() ||
        !names->value.IsArray() || names->value.Size() != coop::kSeats ||
        readies == doc.MemberEnd() || !readies->value.IsArray() ||
        readies->value.Size() != coop::kSeats) {
        return ReadStatus::Invalid;
    }
    for (int i = 0; i < coop::kSeats; ++i) {
        if (!roles->value[i].IsInt() || !validRole(roles->value[i].GetInt()) ||
            !names->value[i].IsString() ||
            names->value[i].GetStringLength() > kMaxString || !readies->value[i].IsBool()) {
            return ReadStatus::Invalid;
        }
        next.roles[i] = roles->value[i].GetInt();
        next.names[i].assign(names->value[i].GetString(), names->value[i].GetStringLength());
        next.readies[i] = readies->value[i].GetBool();
    }

    packet = std::move(next);
    buffer.erase(0, 4 + size);
    return ReadStatus::Complete;
}

}  // namespace sbire::net
