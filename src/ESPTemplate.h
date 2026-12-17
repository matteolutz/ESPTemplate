#ifndef ESP_TEMPLATE_H
#define ESP_TEMPLATE_H

#include <Arduino.h>

#include "HttpStream.h"
#include "StreamCallback.h"

namespace esptemplate
{
    /// Identifies whether a template token writes literal text or a runtime value.
    enum class TokenType : uint8_t
    {
        Literal,
        Placeholder
    };

    /// Describes one segment of a template.
    ///
    /// Literal offsets and lengths are byte-based and refer to the template
    /// string. Placeholder indices refer to entries in the TemplateValue array.
    struct TemplateToken
    {
        TokenType type;

        union
        {
            struct
            {
                /// Byte offset of this literal segment in the template string.
                uint16_t offset;
                /// Number of bytes in this literal segment.
                uint16_t length;
            } literal;

            /// Index of the runtime value to render for this placeholder.
            uint16_t placeholderIdx;
        };
    };

    /// A typed value to substitute for a placeholder during rendering.
    struct TemplateValue
    {
        TemplateValue() {}

        /// Selects which member of the value union is active.
        enum class Type : uint8_t
        {
            String,
            Integer,
            UnsignedInteger,
            Float,
            Boolean,
            Color,
            Stream
        } type;

        /// Storage for the value selected by `type`.
        union
        {
            const char *stringValue;
            int32_t intValue;
            uint32_t uintValue;
            float floatValue;
            bool boolValue;
            uint32_t colorValue;
            StreamCallback streamCb;
        };

        /// Creates a string value. The string must remain valid while rendering.
        static TemplateValue string(const char *value)
        {
            TemplateValue v;
            v.type = Type::String;
            v.stringValue = value;
            return v;
        }

        /// Creates a signed integer value.
        static TemplateValue integer(int32_t value)
        {
            TemplateValue v;
            v.type = Type::Integer;
            v.intValue = value;
            return v;
        }

        /// Creates an unsigned integer value.
        static TemplateValue unsignedInteger(uint32_t value)
        {
            TemplateValue v;
            v.type = Type::UnsignedInteger;
            v.uintValue = value;
            return v;
        }

        /// Creates a floating-point value.
        static TemplateValue floating(float value)
        {
            TemplateValue v;
            v.type = Type::Float;
            v.floatValue = value;
            return v;
        }

        /// Creates a boolean value, rendered as `true` or `false`.
        static TemplateValue boolean(bool value)
        {
            TemplateValue v;
            v.type = Type::Boolean;
            v.boolValue = value;
            return v;
        }

        /// Creates a color value.
        static TemplateValue color(uint32_t value)
        {
            TemplateValue v;
            v.type = Type::Color;
            v.colorValue = value;
            return v;
        }

        /// Creates a callback value that writes to the rendering destination.
        static TemplateValue stream(StreamCallback streamCb)
        {
            TemplateValue v;
            v.type = Type::Stream;
            v.streamCb = streamCb;
            return v;
        }
    };

    /// Writes a tokenized template and its runtime values to an Arduino Print.
    ///
    /// The template and token table are read from program memory. Literal token
    /// offsets and lengths must refer to bytes in `templat`; placeholder indices
    /// must refer to entries in `values`. Pass nullptr for `values` when
    /// `valueCount` is zero. The writer is flushed after rendering.
    void render(Print &writer, const char *templat, const TemplateToken *tokens, size_t tokenCount, const TemplateValue *values, size_t valueCount);

    /// Writes one TemplateValue to the output writer.
    void renderTokenValue(Print &writer, const TemplateValue &value);
}

#endif // ESP_TEMPLATE_H