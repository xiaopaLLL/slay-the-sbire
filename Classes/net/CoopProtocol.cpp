#include "net/CoopProtocol.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <stdexcept>
#include <type_traits>
#include <utility>

#include "data/CardLibrary.h"
#include "data/CharacterLibrary.h"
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
                ar("logFrom", obj.logFrom);
                ar("lines", obj.newLogLines);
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
        ar("available", obj.available);
        ar("columns", obj.columns);
        ar("route", obj.route);
        // 整局牌组只在地图和战斗载入时同步，逐次出牌不重复传输。
        if (obj.stage == Stage::Map || obj.stage == Stage::Loading)
            ar("ownDeck", obj.ownDeck);
        ar("hand", obj.hand);
        ar("enemies", obj.enemies);
        ar("choices", obj.choices);
        ar("encounter", obj.encounter);
        ar("notice", obj.notice);
        ar("preview", obj.preview);
        ar("boss", obj.boss);
        ar("events", obj.events);
        // 仅终结战斗的那一包带最终棋盘。奖励页后续的确认无需重复发送。
        if (!obj.events.empty() && (obj.stage == Stage::Reward || terminal(obj.stage))) {
            if constexpr (!std::is_const_v<T>)
                obj.finalBoard.emplace();
            if (!obj.finalBoard)
                throw Invalid{};
            ar("final", *obj.finalBoard);
        }
    } else if constexpr (std::is_same_v<Data, play::BoardView>) {
        ar("turn", obj.turn);
        ar("players", obj.players);
        ar("enemies", obj.enemies);
    } else if constexpr (std::is_same_v<Data, BattleEvent>) {
        ar("kind", obj.kind);
        ar("source", obj.sourceId);
        ar("targets", obj.targets);
        ar("card", obj.cardId);
        ar("intent", obj.intent);
        ar("token", obj.handToken);
    } else if constexpr (std::is_same_v<Data, PlayerView>) {
        ar("name", obj.name);
        ar("instance", obj.instanceId);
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
        ar("heal", obj.healAmount);
        ar("added", obj.cardsAdded);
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
        ar("playable", obj.playable);
    } else if constexpr (std::is_same_v<Data, EnemyView>) {
        ar("instance", obj.instanceId);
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

bool validEvent(const BattleEvent& event) {
    auto player = [](const std::string& id) { return id == "player_0" || id == "player_1"; };
    auto enemy = [](const std::string& id) { return id == "enemy_0" || id == "enemy_1"; };
    if (event.targets.size() > kSeats || !within(event.intent, IntentKind::Unknown))
        return false;
    for (const auto& target : event.targets)
        if (!player(target) && !enemy(target))
            return false;
    switch (event.kind) {
        case BattleEventKind::Card:
            return player(event.sourceId) && CardLibrary::contains(event.cardId) &&
                   event.intent == IntentKind::Unknown;
        case BattleEventKind::Enemy:
            return enemy(event.sourceId) && event.cardId.empty() &&
                   std::all_of(event.targets.begin(), event.targets.end(), player);
        case BattleEventKind::Fallen:
            return (player(event.sourceId) || enemy(event.sourceId)) && event.cardId.empty() &&
                   event.targets.empty() && event.intent == IntentKind::Unknown;
    }
    return false;
}

// 普通快照与末帧走同样的席位、隐私和单位校验。
bool validBoard(const play::BoardView& v, Stage stage, int self) {
    const bool battle = stage == Stage::Loading || stage == Stage::Battle;
    if (battle != !v.enemies.empty() || v.enemies.size() > 2)
        return false;
    for (int i = 0; i < kSeats; ++i) {
        const auto& p = v.players[i];
        if (p.instanceId != (battle ? "player_" + std::to_string(i) : "") ||
            (i != self && (p.draw != 0 || p.discard != 0)))
            return false;
        if ((p.role != -1 && !isKnownCharacter(static_cast<CharacterId>(p.role))) ||
            p.name.size() > 48 || p.hp < 0 || p.hp > p.maxHp || p.cardsAdded < 0 ||
            p.cardsAdded > p.deckSize || p.healAmount < 0 || p.healAmount > p.maxHp - p.hp ||
            (stage != Stage::Rest && p.healAmount != 0) || p.energy < 0 ||
            p.energy > kEnergyPerTurn || p.block < 0 || p.poison < 0 || p.played < 0 ||
            p.deckSize < 0 || p.draw < 0 || p.discard < 0 || p.wins < 0 || p.wins > 16 ||
            p.maxHp > 10000 || p.relics.size() > 5 || p.handSize < 0 || p.handSize > kMaxHandSize ||
            (stage != Stage::Lobby && (p.role < 0 || p.maxHp <= 0)))
            return false;
        for (const auto& id : p.relics)
            if (!isKnownRelic(id))
                return false;
    }
    for (std::size_t i = 0; i < v.enemies.size(); ++i) {
        const auto& e = v.enemies[i];
        if (e.instanceId != "enemy_" + std::to_string(i))
            return false;
        if (!isKnownEnemy(e.type) || !within(e.kind, IntentKind::Unknown) || e.hp < 0 ||
            e.incoming < 0 || e.incoming > 1000000 || e.block < 0 || e.poison < 0 || e.maxHp <= 0 ||
            e.maxHp > 100000 || e.hp > e.maxHp)
            return false;
    }
    return true;
}

bool validView(const View& v) {
    if (!within(v.stage, Stage::Defeat) || v.self < 0 || v.self >= kSeats || v.room <= 0 ||
        v.step <= 0 || v.revision <= 0 || v.turn < 0 || v.hand.size() > kMaxHandSize ||
        v.choices.size() > 3 || v.route.size() > 17 ||
        (!v.preview.empty() && !CardLibrary::contains(v.preview)) || v.events.size() > 6 ||
        !std::all_of(v.events.begin(), v.events.end(), validEvent))
        return false;

    // 只有本人的 Card 事件可以带本人令牌。队友牌由公开的 cardId 生成。
    for (const auto& event : v.events) {
        const bool own = event.kind == BattleEventKind::Card &&
                         event.sourceId == "player_" + std::to_string(v.self);
        if (own ? (event.handToken <= 0 || event.handToken % kSeats != v.self)
                : event.handToken != 0)
            return false;
    }
    const bool battle = v.stage == Stage::Loading || v.stage == Stage::Battle;
    if ((v.stage == Stage::Battle) != (v.turn > 0) || (v.stage == Stage::Map) != !v.map.empty() ||
        (!battle && (!v.hand.empty() || !v.preview.empty())) ||
        (v.stage == Stage::Reward && v.choices.size() > 3) ||
        (v.stage == Stage::Treasure && (v.choices.empty() || v.choices.size() > 2)) ||
        (v.stage != Stage::Treasure && v.stage != Stage::Reward && !v.choices.empty()))
        return false;
    if (v.stage != Stage::Lobby && (v.route.empty() || v.route.back() != v.node))
        return false;
    if (!validBoard(v, v.stage, v.self))
        return false;
    if (v.finalBoard &&
        (v.finalBoard->turn <= 0 || !validBoard(*v.finalBoard, Stage::Battle, v.self)))
        return false;
    if (v.stage == Stage::Map || v.stage == Stage::Loading) {
        if (v.me().deckSize != static_cast<int>(v.ownDeck.size()) ||
            !std::all_of(v.ownDeck.begin(), v.ownDeck.end(), CardLibrary::contains))
            return false;
    }
    if (v.me().handSize != static_cast<int>(v.hand.size()))
        return false;
    for (const auto& h : v.hand) {
        if (h.token <= 0 || h.token % kSeats != v.self || !CardLibrary::contains(h.id) ||
            (h.playable && !v.canAct()) ||
            std::count_if(v.hand.begin(), v.hand.end(),
                          [&](const auto& c) { return c.token == h.token; }) != 1)
            return false;
    }
    for (const auto& id : v.choices) {
        if (v.stage == Stage::Reward ? !CardLibrary::contains(id) : !isKnownRelic(id))
            return false;
    }
    if (v.stage == Stage::Map) {
        auto valid = [&](int n) { return n >= 0 && n < static_cast<int>(v.map.size()); };
        if (!valid(v.node) || v.columns != 7 || v.map[v.node].next.empty() ||
            v.available != v.map[v.node].next)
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

// 只有载入、战斗、领奖和战果可以沿用当前战斗的公开日志。
static bool carriesLog(Stage stage) {
    return stage == Stage::Loading || stage == Stage::Battle || stage == Stage::Reward ||
           terminal(stage);
}

static std::size_t logCursor(const play::GameView& previous, const play::GameView& next) {
    return previous.node == next.node && carriesLog(next.stage) ? previous.log.size() : 0;
}

Packet snapshot(const play::GameView& previous, View next) {
    Packet packet;
    packet.type = Message::Snapshot;
    const auto from = logCursor(previous, next);
    packet.logFrom = static_cast<int>(from);
    if (from < next.log.size())
        packet.newLogLines.assign(next.log.begin() + from, next.log.end());
    next.log.clear();
    if (next.revision == previous.revision) {
        next.events.clear();  // 重复请求和拒绝回执不携带上一次出牌。
        next.finalBoard.reset();
    }
    packet.view = std::move(next);
    return packet;
}

bool restoreLog(const play::GameView& previous, const Packet& packet, View& next) {
    const auto expected = logCursor(previous, packet.view);
    if (packet.logFrom < 0 || static_cast<std::size_t>(packet.logFrom) != expected ||
        (!carriesLog(packet.view.stage) && !packet.newLogLines.empty()))
        return false;
    next = packet.view;
    if (expected)
        next.log = previous.log;
    next.log.insert(next.log.end(), packet.newLogLines.begin(), packet.newLogLines.end());
    return true;
}

std::string encode(const Packet& packet) {
    rapidjson::StringBuffer buffer;
    rapidjson::Writer<rapidjson::StringBuffer> writer(buffer);
    Output output{writer};
    try {
        output.put(packet);
    } catch (const Invalid&) {
        return {};
    }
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
        (next.type == Message::Snapshot && (next.logFrom < 0 || !validView(next.view))) ||
        (next.type == Message::Preview && !next.text.empty() &&
         !CardLibrary::contains(next.text))) {
        return ReadStatus::Invalid;
    }
    packet = std::move(next);
    buffer.erase(0, length + 4);
    return ReadStatus::Complete;
}

}  // namespace sbire::net
