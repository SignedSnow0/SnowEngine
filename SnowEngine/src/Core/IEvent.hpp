#pragma once

#include <functional>
#include <iostream>
#include <memory>
#include <unordered_map>
#include <utility>

#include "Core/Types.h"

namespace SnowEngine {
template <typename Sender, typename... Args> class IEvent {
public:
    using Subscriber = std::function<void(const Sender *sender, Args...)>;

    u32 Subscribe(Subscriber listener) {
        mCount++;
        mSubscribers[mCount] = std::move(listener);
        return mCount;
    }

    void Unsubscribe(u32 subscriptionId) { mSubscribers.erase(subscriptionId); }

private:
    friend Sender;

    void Invoke(const Sender *sender, Args... args) {
        auto listeners_copy = mSubscribers;
        for (const auto &[_, listener] : listeners_copy) {
            listener(sender, args...);
        }
    }

    void operator()(const Sender *sender, Args... args) {
        Invoke(sender, args...);
    }

    u32 mCount{0};
    std::unordered_map<u32, Subscriber> mSubscribers;
};

template <typename... Args> class IAnonymousEvent {
public:
    using Subscriber = std::function<void(Args...)>;

    u32 Subscribe(Subscriber listener) {
        mSubscribers[mCount] = std::move(listener);
        mCount++;
        return mCount;
    }

    void Unsubscribe(u32 subscriptionId) { mSubscribers.erase(subscriptionId); }

    void Invoke(Args... args) {
        auto listeners_copy = mSubscribers;
        for (const auto &[_, listener] : listeners_copy) {
            listener(args...);
        }
    }

    void operator()(Args... args) { Invoke(args...); }

private:
    u32 mCount{0};
    std::unordered_map<u32, Subscriber> mSubscribers;
};
} // namespace SnowEngine