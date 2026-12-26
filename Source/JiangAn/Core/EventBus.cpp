#include "EventBus.h"

namespace JiangAn
{
FEventBus::FToken FEventBus::Subscribe(EGameEvent Event, FHandler Handler)
{
    if (!Handler) return 0;
    const auto Token = Next++;
    Listeners.emplace(Token, FListener{Event, std::make_shared<FHandler>(std::move(Handler))});
    return Token;
}

bool FEventBus::Unsubscribe(FToken Token)
{
    return Listeners.erase(Token) != 0;
}

void FEventBus::Publish(EGameEvent Event, const FEventPayload& Payload) const
{
    const auto Limit = Next;
    auto It = Listeners.begin();
    while (It != Listeners.end() && It->first < Limit)
    {
        if (It->second.Event != Event) { ++It; continue; }
        const auto Token = It->first;
        // 回调可能删除当前或下一个监听器。保留当前函数，按序号重新定位。
        const auto Handler = It->second.Handler;
        (*Handler)(Payload);
        It = Listeners.upper_bound(Token);
    }
}
}
