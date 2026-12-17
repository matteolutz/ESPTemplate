#ifndef HTTP_STREAM_H
#define HTTP_STREAM_H

#include <Arduino.h>

namespace esptemplate
{
    /// Adapts a connected Arduino client to Print for a simple HTTP response.
    ///
    /// The client must provide write(), flush(), and stop() methods and must
    /// outlive this adapter. Construction sends the HTTP status line and headers;
    /// destruction flushes and stops the client.
    template <typename T>
    class HttpStream : public Print
    {
    public:
        /// Starts a response with the given status and content type.
        ///
        /// Defaults to status 200 and content type "text/html". The response
        /// includes a Connection: close header.
        HttpStream(T &client, int statusCode = 200, const char *contentType = "text/html")
            : m_Client(client), statusCode(statusCode), contentType(contentType)
        {
            sendDefaultHeaders();
        }

        /// Flushes and closes the client.
        ~HttpStream()
        {
            m_Client.flush();
            m_Client.stop();
        }

        size_t write(uint8_t b) override
        {
            checkForHeaders();
            return m_Client.write(b);
        }

        size_t write(const uint8_t *buffer, size_t size) override
        {
            checkForHeaders();
            return m_Client.write(buffer, size);
        }

        void sendHeader(const char *name, const char *value)
        {
            if (m_HeadersSent)
                return;

            m_Client.write(name);
            m_Client.write(": ");
            m_Client.write(value);
            m_Client.write("\r\n");
        }

    private:
        T &m_Client;

        int statusCode;
        const char *contentType;

        bool m_HeadersSent = false;

        void checkForHeaders()
        {
            if (!m_HeadersSent)
            {
                m_Client.write("\r\n");
                m_HeadersSent = true;
            }
        }

        void sendDefaultHeaders()
        {
            m_Client.write("HTTP/1.1 ");
            m_Client.write(String(statusCode).c_str());
            m_Client.write(" \r\n");
            sendHeader("Content-Type", contentType);
            sendHeader("Connection", "close");
        }
    };
}

#endif // HTTP_STREAM_H