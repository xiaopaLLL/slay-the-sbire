# Deck 模块

## Deck 是什么

`Deck` 管理**本场战斗的牌**。整局牌组由 `RunState` 保存为卡牌 ID，开战时再按这些 ID 创建本场使用的卡牌对象。[Deck.h](../Classes/core/Deck.h#L13) · [整局牌组](../Classes/run/RunState.h#L30) · [战斗组装](../Classes/run/BattleBuilder.cpp#L15)

## 三个成员分别存什么

三堆牌的类型都是 `std::vector<std::shared_ptr<Card>>`，可以分两层理解。[三个牌堆字段](../Classes/core/Deck.h#L46)

- **外层 `std::vector` 管顺序和位置。** 它记录这一堆有哪些牌、哪张在末尾，也支持通过下标访问手牌。
- **内层 `std::shared_ptr<Card>` 管卡牌对象的生命周期。** 每个元素都指向一张实际的 `Card`。抽牌时把指针从抽牌堆移到手牌，指向的还是同一个对象。最后一个拥有它的 `shared_ptr` 释放后，该对象才会销毁。

- **`drawPile_`（抽牌堆）** 保存等待被抽到的牌。末尾是下一张要抽的牌，抽走后用 `pop_back()` 删掉原位置。[从末尾抽牌](../Classes/core/Deck.cpp#L20)
- **`hand_`（手牌）** 保存玩家当前能看到和选择的牌。新抽到的牌放在末尾，界面按这个列表的顺序展示。`takeFromHand(index)` 用从 `0` 开始的下标取牌。比如 `[A, B, C]` 中取走下标 `1` 的 `B`，手牌变成 `[A, C]`，`C` 的下标也变成 `1`。[手牌展示](../Classes/scenes/BattleScene.cpp#L426) · [移出手牌](../Classes/core/Deck.cpp#L57)
- **`discardPile_`（弃牌堆）** 保存结算后的牌、回合结束时剩下的手牌，以及战斗结束时取消的待结算牌。每张牌追加到列表末尾，重洗时整堆移回抽牌堆。[放入弃牌堆](../Classes/core/Deck.cpp#L67) · [批量弃牌](../Classes/core/Deck.cpp#L42) · [取消待结算牌](../Classes/core/BattleEngine.cpp#L375)

### 用 A、B、C 看取牌顺序

- **抽牌堆**当前是 `[A, B, C]`。`draw()` 用 `back()` 取末尾的牌，再用 `pop_back()` 移除它。连续抽完这三张的顺序是 **C → B → A**，每张都进入手牌。[抽牌实现](../Classes/core/Deck.cpp#L20)
- **待结算队列**依次收到玩家打出的 A、B、C。常规出牌用 `enqueueBack()` 放到队尾，引擎用 `popFront()` 从队首取出。依次结算这三张的顺序是 **A → B → C**，每张结算后进入弃牌堆。[出牌入队](../Classes/core/BattleEngine.cpp#L100) · [队首出队](../Classes/core/CardPlayQueue.cpp#L41) · [结算后弃置](../Classes/core/BattleEngine.cpp#L145)

## 三堆牌怎样流转

### 开战和抽牌

开战时，`BattleState` 逐张调用 `addCard()`，把带进本场的牌放入 `drawPile_`，然后 `BattleEngine::start()` 洗乱抽牌堆。每个玩家回合开始时尝试抽 5 张，「疾行」等抽牌效果也走同一个 `draw()`。[装入卡牌](../Classes/core/BattleState.cpp#L22) · [开战洗牌](../Classes/core/BattleEngine.cpp#L32) · [回合抽牌](../Classes/core/BattleEngine.cpp#L61) · [抽牌效果](../Classes/core/Effect.cpp#L106)

`draw()` 每抽一张前先检查手牌。手牌达到上限 10 张时，本次抽牌结束。还有空位且还要抽牌时，如果抽牌堆见底，就交换 `drawPile_` 和 `discardPile_`，洗乱新的抽牌堆，再继续抽。原抽牌堆是空的，因此交换后的弃牌堆也为空。两个牌堆都空时停止，`draw()` 返回实际抽到的张数。[手牌上限](../Classes/core/BattleTypes.h#L125) · [抽牌与重洗](../Classes/core/Deck.cpp#L20)

例如抽牌堆有 1 张、手牌有 8 张、弃牌堆有 3 张。请求抽 3 张时，先抽走原抽牌堆的最后一张，再洗回 3 张弃牌并抽 1 张。这时手牌已满，实际抽到 2 张。结算后的张数是抽牌堆 2、手牌 10、弃牌堆 0。

### 出牌和结束回合

出牌通过校验后，引擎用 `takeFromHand()` 把牌移出 `hand_`，暂存在待结算队列里。比如「疾行」先结算抽牌，此时重洗能用的是之前已经弃掉的牌。「疾行」本身要等卡牌效果和出牌遗物都处理完，才由 `moveToDiscard()` 放进弃牌堆。[出牌入队](../Classes/core/BattleEngine.cpp#L98) · [结算后弃置](../Classes/core/BattleEngine.cpp#L145)

结束回合时，引擎先等待结算队列处理完，再用 `discardHand()` 把剩余手牌移到弃牌堆并清空 `hand_`。随后触发回合结束遗物。因此「发条心脏」此时抽到的牌留在手里，战斗继续时可带到下一回合。[等待队列](../Classes/core/BattleEngine.cpp#L189) · [弃牌与遗物的顺序](../Classes/core/BattleEngine.cpp#L210)

## Deck 接口

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| [addCard](../Classes/core/Deck.cpp#L13) | `std::shared_ptr<Card> card` | `void` | 将有效卡牌放到抽牌堆末尾。 |
| [draw](../Classes/core/Deck.cpp#L20) | `int count`、`Rng& rng` | `int` | 尝试抽 `count` 张，返回实际抽到的张数。需要重洗时使用 `rng`。 |
| [discardHand](../Classes/core/Deck.cpp#L42) | 无 | `int` | 把全部手牌移入弃牌堆，返回弃掉的张数。 |
| [shuffle](../Classes/core/Deck.cpp#L52) | `Rng& rng` | `void` | 洗乱当前抽牌堆。 |
| `empty()` | 无 | `bool` | 检查抽牌堆是否为空。 |
| `handSize()`、`drawPileSize()`、`discardPileSize()` | 无 | `int` | 分别返回手牌、抽牌堆和弃牌堆的张数。 |
| `totalSize()` | 无 | `int` | 返回三个牌堆的张数之和。待结算牌由引擎队列暂管。 |
| `hand()` | 无 | `const std::vector<std::shared_ptr<Card>>&` | 提供当前手牌列表的只读引用。 |
| [takeFromHand](../Classes/core/Deck.cpp#L57) | `int index` | `std::shared_ptr<Card>` | 按从 0 开始的下标移出一张手牌并返回，余下牌的下标随之更新。下标越界时返回 `nullptr`。 |
| [moveToDiscard](../Classes/core/Deck.cpp#L67) | `std::shared_ptr<Card> card` | `void` | 将有效卡牌追加到弃牌堆。 |

```cpp
class Deck {
public:
    void addCard(std::shared_ptr<Card> card);  // 放入抽牌堆

    // 抽牌堆空时可重洗弃牌堆，返回实际抽到的张数。
    int draw(int count, Rng& rng);
    int discardHand();  // 批量弃手牌并返回张数
    void shuffle(Rng& rng);  // 洗当前抽牌堆

    bool empty() const {
        return drawPile_.empty();
    }
    int handSize() const {
        return static_cast<int>(hand_.size());
    }
    int drawPileSize() const {
        return static_cast<int>(drawPile_.size());
    }
    int discardPileSize() const {
        return static_cast<int>(discardPile_.size());
    }
    int totalSize() const {
        return drawPileSize() + handSize() + discardPileSize();
    }

    const std::vector<std::shared_ptr<Card>>& hand() const {
        return hand_;
    }
    std::shared_ptr<Card> takeFromHand(int index);  // 把手牌交给调用方

    void moveToDiscard(std::shared_ptr<Card> card);  // 放入弃牌堆

private:
    std::vector<std::shared_ptr<Card>> drawPile_;  // 抽牌堆
    std::vector<std::shared_ptr<Card>> hand_;  // 手牌
    std::vector<std::shared_ptr<Card>> discardPile_;  // 弃牌堆
};
```
