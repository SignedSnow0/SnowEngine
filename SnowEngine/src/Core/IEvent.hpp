#pragma once

#include <functional>
#include <unordered_map>
#include <utility>

#include "Core/Types.h"

namespace SnowEngine {
/**
 * @brief Typed event that forwards a sender pointer and arbitrary arguments
 * to all subscribed listeners.
 *
 * @tparam Sender The type of the object that emits the event.
 * @tparam Args The argument types passed to each subscriber when the event
 * is invoked.
 */
template <typename Sender, typename... Args> class IEvent {
public:
    /// Callback type invoked with the sender and the event arguments.
    using Subscriber = std::function<void(const Sender *sender, Args...)>;

    /**
     * @brief Subscribes a listener to the event.
     *
     * @param listener The callback to invoke when the event is fired.
     * @return u32 A unique subscription identifier that can be used to
     * unsubscribe the listener later.
     */
    u32 Subscribe(Subscriber listener) {
        mCount++;
        mSubscribers[mCount] = std::move(listener);
        return mCount;
    }

    /**
     * @brief Unsubscribes a previously registered listener from the event.
     *
     * @param subscriptionId The identifier returned by Subscribe().
     */
    void Unsubscribe(u32 subscriptionId) { mSubscribers.erase(subscriptionId); }

    /**
     * @brief Invokes all subscribed listeners with the given sender and
     * arguments.
     *
     * Listeners are invoked on a copy of the subscriber map, so subscribing or
     * unsubscribing during an invocation is safe.
     *
     * @param sender The object emitting the event.
     * @param args The arguments forwarded to each listener.
     */
    void Invoke(const Sender *sender, Args... args) {
        auto listeners_copy = mSubscribers;
        for (const auto &[_, listener] : listeners_copy) {
            listener(sender, args...);
        }
    }

    /**
     * @brief Function-call operator forwarding to Invoke().
     *
     * @param sender The object emitting the event.
     * @param args The arguments forwarded to each listener.
     */
    void operator()(const Sender *sender, Args... args) {
        Invoke(sender, args...);
    }

private:
    u32 mCount{0};
    std::unordered_map<u32, Subscriber> mSubscribers;
};

/**
 * @brief Typed event without a sender that forwards arbitrary arguments to
 * all subscribed listeners.
 *
 * @tparam Args The argument types passed to each subscriber when the event
 * is invoked.
 */
template <typename... Args> class IAnonymousEvent {
public:
    /// Callback type invoked with the event arguments.
    using Subscriber = std::function<void(Args...)>;

    /**
     * @brief Subscribes a listener to the event.
     *
     * @param listener The callback to invoke when the event is fired.
     * @return u32 A unique subscription identifier that can be used to
     * unsubscribe the listener later.
     */
    u32 Subscribe(Subscriber listener) {
        mCount++;
        mSubscribers[mCount] = std::move(listener);
        return mCount;
    }

    /**
     * @brief Unsubscribes a previously registered listener from the event.
     *
     * @param subscriptionId The identifier returned by Subscribe().
     */
    void Unsubscribe(u32 subscriptionId) { mSubscribers.erase(subscriptionId); }

    /**
     * @brief Invokes all subscribed listeners with the given arguments.
     *
     * Listeners are invoked on a copy of the subscriber map, so subscribing or
     * unsubscribing during an invocation is safe.
     *
     * @param args The arguments forwarded to each listener.
     */
    void Invoke(Args... args) {
        auto listeners_copy = mSubscribers;
        for (const auto &[_, listener] : listeners_copy) {
            listener(args...);
        }
    }

    /**
     * @brief Function-call operator forwarding to Invoke().
     *
     * @param args The arguments forwarded to each listener.
     */
    void operator()(Args... args) { Invoke(args...); }

private:
    u32 mCount{0};
    std::unordered_map<u32, Subscriber> mSubscribers;
};
} // namespace SnowEngine
