#ifndef STREAM_CALLBACK_H
#define STREAM_CALLBACK_H

#include <Arduino.h>

namespace esptemplate
{
    /// A non-owning callback that writes dynamic content to a Print destination.
    ///
    /// The wrapped callable must accept a Print&. It is invoked synchronously
    /// when the callback is used, and the callable must remain alive until then.
    class StreamCallback
    {
    private:
        const void *m_Context = nullptr;
        void (*m_Invoke)(const void *, Print &) = nullptr;

    public:
        StreamCallback() = default;

        /// Wraps a callable by reference; this object does not own or copy it.
        template <typename Func>
        StreamCallback(const Func &func) noexcept
            : m_Context(static_cast<const void *>(&func)),
              m_Invoke([](const void *ctx, Print &writer)
                       { (*static_cast<const Func *>(ctx))(writer); }) {}

        /// Invokes the wrapped callable with the output destination.
        void operator()(Print &writer) const
        {
            if (m_Invoke)
                m_Invoke(m_Context, writer);
        }
    };

}

#endif // STREAM_CALLBACK_H