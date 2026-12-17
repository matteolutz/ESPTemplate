#include "ESPTemplate.h"

namespace esptemplate
{
    void render(Print &writer, const char *templat, const TemplateToken *tokens, size_t tokenCount, const TemplateValue *values, size_t valueCount)
    {
        // buffer for outputting literals, so we
        // don't have to call `.write` for every single character.
        char buffer[64];

        for (size_t i = 0; i < tokenCount; ++i)
        {
            TemplateToken token;
            memcpy_P(&token, &tokens[i], sizeof(TemplateToken));

            switch (token.type)
            {
            case TokenType::Literal:
            {
                size_t offset = token.literal.offset;
                size_t remaining = token.literal.length;
                while (remaining > 0)
                {
                    size_t chunkSize = min(remaining, sizeof(buffer));
                    memcpy_P(buffer, templat + offset, chunkSize);
                    writer.write(buffer, chunkSize);
                    offset += chunkSize;
                    remaining -= chunkSize;
                }
                break;
            }
            case TokenType::Placeholder:
                if (token.placeholderIdx < valueCount)
                {
                    renderTokenValue(writer, values[token.placeholderIdx]);
                }
                break;
            }
        }

        writer.flush();
    }

    void renderTokenValue(Print &writer, const TemplateValue &value)
    {
        switch (value.type)
        {
        case TemplateValue::Type::String:
            writer.print(value.stringValue);
            break;
        case TemplateValue::Type::Integer:
            writer.print(value.intValue);
            break;
        case TemplateValue::Type::UnsignedInteger:
            writer.print(value.uintValue);
            break;
        case TemplateValue::Type::Float:
            writer.print(value.floatValue);
            break;
        case TemplateValue::Type::Boolean:
            writer.print(value.boolValue ? "true" : "false");
            break;
        case TemplateValue::Type::Color:
            // Render color as hex string, e.g., #RRGGBB
            char colorBuffer[8];
            snprintf(colorBuffer, sizeof(colorBuffer), "#%06X", value.colorValue & 0xFFFFFF);
            writer.print(colorBuffer);
            break;
        case TemplateValue::Type::Stream:
            value.streamCb(writer);
            break;
        }
    }
}