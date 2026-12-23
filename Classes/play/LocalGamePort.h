#pragma once

#include <memory>
#include "play/IGamePort.h"

namespace sbire::play {

// 端口独占本地会话，只对页面公开 IGamePort 的值接口。
class LocalGamePort final : public IGamePort {
public:
    LocalGamePort(CharacterId character, std::uint32_t seed);
    ~LocalGamePort() override;
    Receipt submit(const Input& input) override;
    const GameView& view() const override {
        return view_;
    }
    PortUpdate poll() override;

private:
    std::unique_ptr<GameSession> game_;
    GameView view_;
    PortUpdate updates_;
};

}  // namespace sbire::play
