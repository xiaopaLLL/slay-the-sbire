#include "net/CoopProtocol.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <stdexcept>
#include <type_traits>
#include <utility>

#include "data/CardLibrary.h"
#include "data/EnemyLibrary.h"
#include "data/RelicLibrary.h"
#include "json/document.h"
#include "json/stringbuffer.h"
#include "json/writer.h"

namespace sbire::net {
namespace {
using namespace coop;

struct Invalid {};

// 字段名和顺序只写一遍，同一描述用于编码、解码。不会序列化 C++ 对象的内存。
template <class Archive, class T>
void fields(Archive& ar, T& obj) {
    using Data = std::remove_const_t<T>;
    if constexpr (std::is_same_v<Data, Packet>) {
        ar("type", obj.type);
        ar("protocol", obj.protocol);
        ar("rules", obj.rules);
        ar("content", obj.content);
        switch (obj.type) {
            case Message::Action:
                ar("command", obj.command);
                break;
            case Message::Snapshot:
                ar("ack", obj.ack);
                ar("reason", obj.text);
                ar("state", obj.view);
                break;
            case Message::Preview:
                ar("room", obj.view.room);
                ar("step", obj.view.step);
                ar("turn", obj.view.turn);
                ar("card", obj.text);
                break;
            case Message::Join:
            case Message::Leave:
            case Message::Reject:
                ar("text", obj.text);
                break;
            case Message::Ping:
                break;
        }
    } else if constexpr (std::is_same_v<Data, Command>) {
        ar("room", obj.room);
        ar("step", obj.step);
        ar("turn", obj.turn);
        ar("request", obj.number);
        ar("op", obj.action.op);
        ar("value", obj.action.value);
        ar("target", obj.action.target);
    } else if constexpr (std::is_same_v<Data, View>) {
        ar("self", obj.self);
        ar("room", obj.room);
        ar("step", obj.step);
        ar("revision", obj.revision);
        ar("stage", obj.stage);
        ar("turn", obj.turn);
        ar("node", obj.node);
        ar("selection", obj.selection);
        ar("players", obj.players);
        ar("map", obj.map);
        ar("route", obj.route);
        ar("hand", obj.hand);
        ar("enemies", obj.enemies);
        ar("choices", obj.choices);
        ar("log", obj.log);
        ar("encounter", obj.encounter);
        ar("notice", obj.notice);
        ar("preview", obj.preview);
        ar("actor", obj.actor);
        ar("target", obj.target);
        ar("playedCard", obj.playedCard);
    } else if constexpr (std::is_same_v<Data, PlayerView>) {
        ar("name", obj.name);
        ar("role", obj.role);
        ar("ready", obj.ready);
        ar("ended", obj.ended);
        ar("hp", obj.hp);
        ar("maxHp", obj.maxHp);
        ar("block", obj.block);
        ar("poison", obj.poison);
        ar("strength", obj.strength);
        ar("energy", obj.energy);
        ar("played", obj.played);
        ar("handSize", obj.handSize);
        ar("deckSize", obj.deckSize);
        ar("draw", obj.draw);
        ar("discard", obj.discard);
        ar("wins", obj.wins);
        ar("relics", obj.relics);
    } else if constexpr (std::is_same_v<Data, MapNode>) {
        ar("id", obj.id);
        ar("row", obj.row);
        ar("column", obj.column);
        ar("type", obj.type);
        ar("next", obj.next);
        ar("visited", obj.visited);
    } else if constexpr (std::is_same_v<Data, HandCard>) {
        ar("id", obj.id);
        ar("token", obj.token);
    } else if constexpr (std::is_same_v<Data, EnemyView>) {
        ar("id", obj.type);
        ar("name", obj.name);
        ar("intent", obj.intent);
        ar("kind", obj.kind);
        ar("incoming", obj.incoming);
        ar("hp", obj.hp);
        ar("maxHp", obj.maxHp);
        ar("block", obj.block);
        ar("poison", obj.poison);
        ar("strength", obj.strength);
    }
}

struct Output {
    rapidjson::Writer<rapidjson::StringBuffer>& writer;
    template <class T>
    void operator()(const char* name, const T& value) {
        writer.Key(name);
        put(value);
    }
    void put(int v) {
        writer.Int(v);
    }
    void put(bool v) {
        writer.Bool(v);
    }
    void put(const std::string& v) {
        writer.String(v.data(), static_cast<rapidjson::SizeType>(v.size()));
    }
    template <class T>
    void sequence(const T& v) {
        writer.StartArray();
        for (const auto& element : v) put(element);
        writer.EndArray();
    }
    template <class T>
    void put(const std::vector<T>& v) {
        sequence(v);
    }
    template <class T, std::size_t N>
    void put(const std::array<T, N>& v) {
        sequence(v);
    }
    template <class T>
    void put(const T& v) {
        if constexpr (std::is_enum_v<T>) {
            put(static_cast<int>(v));
        } else {
            writer.StartObject();
            fields(*this, v);
            writer.EndObject();
        }
    }
};

struct Input {
    const rapidjson::Value& obj;
    template <class T>
    void operator()(const char* name, T& v) {
        const auto it = obj.FindMember(name);
        if (it == obj.MemberEnd())
            throw Invalid{};
        get(it->value, v);
    }
    static void get(const rapidjson::Value& x, int& v) {
        if (!x.IsInt())
            throw Invalid{};
        v = x.GetInt();
    }
    static void get(const rapidjson::Value& x, bool& v) {
        if (!x.IsBool())
            throw Invalid{};
        v = x.GetBool();
    }
    static void get(const rapidjson::Value& x, std::string& v) {
        if (!x.IsString() || x.GetStringLength() > 1024)
            throw Invalid{};
        v.assign(x.GetString(), x.GetStringLength());
        if (v.find('\0') != std::string::npos)
            throw Invalid{};
    }
    template <class T>
    static void get(const rapidjson::Value& x, std::vector<T>& v) {
        if (!x.IsArray() || x.Size() > 192)
            throw Invalid{};
        v.resize(x.Size());
        for (rapidjson::SizeType i = 0; i < x.Size(); ++i) get(x[i], v[i]);
    }
    template <class T, std::size_t N>
    static void get(const rapidjson::Value& x, std::array<T, N>& v) {
        if (!x.IsArray() || x.Size() != N)
            throw Invalid{};
        for (rapidjson::SizeType i = 0; i < x.Size(); ++i) get(x[i], v[i]);
    }
    template <class T>
    static void get(const rapidjson::Value& x, T& v) {
        if constexpr (std::is_enum_v<T>) {
            int n;
            get(x, n);
            v = static_cast<T>(n);
        } else {
            if (!x.IsObject())
                throw Invalid{};
            Input reader{x};
            fields(reader, v);
        }
    }
};

template <class E>
bool within(E value, E last) {
    return static_cast<int>(value) >= 0 && value <= last;
}

bool validCard(const std::string& id) {
    static const auto all = CardLibrary::allCardIds();
    return std::find(all.begin(), all.end(), id) != all.end();
}

bool validView(const View& v) {
    if (!within(v.stage, Stage::Defeat) || v.self < 0 || v.self >= kSeats || v.room <= 0 ||
        v.step <= 0 || v.revision <= 0 || v.turn < 0 || v.actor < -1 || v.actor >= kSeats ||
        v.target < -1 || v.target > 1 || v.hand.size() > kMaxHandSize || v.enemies.size() > 2 ||
        v.choices.size() > 3 || v.route.size() > 17 || v.log.size() > 30 ||
        (!v.preview.empty() && !validCard(v.preview)) ||
        (!v.playedCard.empty() && !validCard(v.playedCard)))
        return false;

    const bool battle = v.stage == Stage::Loading || v.stage == Stage::Battle;
    if (battle != !v.enemies.empty() || (v.stage == Stage::Battle) != (v.turn > 0) ||
        (v.stage == Stage::Map) != !v.map.empty() || (v.actor >= 0) != !v.playedCard.empty() ||
        (!battle && (!v.hand.empty() || !v.preview.empty())) ||
        (v.stage == Stage::Reward && v.choices.size() != 3) ||
        (v.stage == Stage::Treasure && (v.choices.empty() || v.choices.size() > 2)) ||
        (v.stage != Stage::Treasure && v.stage != Stage::Reward && !v.choices.empty()))
        return false;
    if (v.stage != Stage::Lobby && (v.route.empty() || v.route.back() != v.node))
        return false;
    for (const auto& p : v.players) {
        if (p.role < -1 || p.role > 1 || p.name.size() > 48 || p.hp < 0 || p.hp > p.maxHp ||
            p.energy < 0 || p.energy > kEnergyPerTurn || p.block < 0 || p.poison < 0 ||
            p.played < 0 || p.deckSize < 0 || p.draw < 0 || p.discard < 0 || p.wins < 0 ||
            p.wins > 16 || p.maxHp > 10000 || p.relics.size() > 5 || p.handSize < 0 ||
            p.handSize > kMaxHandSize || (v.stage != Stage::Lobby && (p.role < 0 || p.maxHp <= 0)))
            return false;
        for (const auto& id : p.relics)
            if (!isKnownRelic(id))
                return false;
    }
    if (v.me().handSize != static_cast<int>(v.hand.size()))
        return false;
    for (const auto& h : v.hand) {
        if (h.token <= 0 || h.token % kSeats != v.self || !validCard(h.id) ||
            std::count_if(v.hand.begin(), v.hand.end(),
                          [&](const auto& c) { return c.token == h.token; }) != 1)
            return false;
    }
    for (const auto& e : v.enemies) {
        if (!isKnownEnemy(e.type) || !within(e.kind, IntentKind::Unknown) || e.hp < 0 ||
            e.incoming < 0 || e.incoming > 1000000 || e.block < 0 || e.poison < 0 || e.maxHp <= 0 ||
            e.maxHp > 100000 || e.hp > e.maxHp)
            return false;
    }
    for (const auto& id : v.choices) {
        if (v.stage == Stage::Reward ? !validCard(id) : !isKnownRelic(id))
            return false;
    }
    if (v.stage == Stage::Map) {
        auto valid = [&](int n) { return n >= 0 && n < static_cast<int>(v.map.size()); };
        if (!valid(v.node) || v.map[v.node].next.empty())
            return false;
        for (const auto& n : v.map) {
            if (!valid(n.id) || &v.map[n.id] != &n || !within(n.type, NodeType::Boss) ||
                n.column < 0 || n.column >= 7 || n.row < 0 || n.row > 16 || n.next.size() > 3 ||
                !std::all_of(n.next.begin(), n.next.end(), valid))
                return false;
        }
    }
    return true;
}

}  // namespace

std::string encode(const Packet& packet) {
    rapidjson::StringBuffer buffer;
    rapidjson::Writer<rapidjson::StringBuffer> writer(buffer);
    Output output{writer};
    output.put(packet);
    const auto size = buffer.GetSize();
    if (size == 0 || size > kMaxMessage)
        return {};
    std::string frame(4, '\0');
    for (int i = 0; i < 4; ++i) {
        frame[i] = static_cast<char>((size >> (24 - 8 * i)) & 255u);
    }
    frame.append(buffer.GetString(), size);
    return frame;
}

ReadStatus readPacket(std::string& buffer, Packet& packet) {
    if (buffer.size() < 4)
        return ReadStatus::Incomplete;
    std::size_t length = 0;
    for (int i = 0; i < 4; ++i) length = (length << 8) | static_cast<unsigned char>(buffer[i]);
    if (!length || length > kMaxMessage)
        return ReadStatus::Invalid;
    if (buffer.size() < 4 + length)
        return ReadStatus::Incomplete;

    rapidjson::Document doc;
    doc.Parse<rapidjson::kParseValidateEncodingFlag | rapidjson::kParseIterativeFlag>(
        buffer.data() + 4, length);
    if (doc.HasParseError() || buffer.find('\0', 4) < length + 4)
        return ReadStatus::Invalid;
    Packet next;
    try {
        Input::get(doc, next);
    } catch (const Invalid&) {
        return ReadStatus::Invalid;
    }
    if (!within(next.type, Message::Reject) ||
        (next.type == Message::Action && !within(next.command.action.op, Op::Hover)) ||
        (next.type == Message::Snapshot && !validView(next.view)) ||
        (next.type == Message::Preview && !next.text.empty() && !validCard(next.text))) {
        return ReadStatus::Invalid;
    }
    packet = std::move(next);
    buffer.erase(0, length + 4);
    return ReadStatus::Complete;
}

}  // namespace sbire::net
