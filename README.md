# ESPTemplate

ESPTemplate is a PlatformIO/Arduino library for compiling HTML templates into flash memory and rendering them with a small number of runtime values.

At build time, ESPTemplate:

- reads `.html` files from a configured source directory;
- removes whitespace and minifies HTML, CSS, and JavaScript;
- replaces placeholders with typed template arguments;
- stores the static HTML and template tokens in `PROGMEM`; and
- generates `src/html_templates.h` with ready-to-use render functions.

## Requirements

- PlatformIO
- the Arduino framework
- Python package support for the PlatformIO build environment

The build script automatically installs `minify-html` with pip if it is not already available.

## Configuration

Create a JSON configuration file in your project root, for example `esptemplate.json`:

```json
{
  "$schema": "https://raw.githubusercontent.com/matteolutz/ESPTemplate/refs/heads/main/config-schema.json",
  "templates": "web"
}
```

The `templates` path is relative to the PlatformIO project root. With the example above, put templates in the project's `web` directory. Only `.html` files directly inside this directory are processed.

Tell PlatformIO where to find the configuration file:

```ini
[env]
esptemplate-config = esptemplate.json
```

The config file must include the required `templates` property. It also supports these optional properties:

| Property       | Description                                                                                                                                 |
| -------------- | ------------------------------------------------------------------------------------------------------------------------------------------- |
| `preScript`    | Path to a PlatformIO Python script to run before templates are built. Relative to the project root.                                         |
| `htmlMinifier` | Custom command used to minify each template instead of the built-in minifier. Use `{file}` where the template file path should be inserted. |

For example:

```json
{
  "$schema": "https://raw.githubusercontent.com/matteolutz/ESPTemplate/refs/heads/main/config-schema.json",
  "templates": "web",
  "preScript": "scripts/prepare_templates.py",
  "htmlMinifier": "my-html-minifier {file}"
}
```

If `htmlMinifier` is omitted, ESPTemplate uses `minify-html` (installing it in the PlatformIO Python environment if necessary). The JSON schema is available at [config-schema.json](config-schema.json).

ESPTemplate generates `include/html_templates.h` during the build. Include this generated header in your code; do not edit it directly, as it is recreated during the build.

## Define a template

Create `web/index.html`:

```html
<!doctype html>
<html>
  <body>
    <p>Hello, {{STRING:NAME}}!</p>
    <p>Count: {{INT:COUNT}}</p>
  </body>
</html>
```

Placeholders use this syntax:

```text
{{TYPE:NAME}}
```

- `TYPE` selects the C++ and generated render-function type.
- `NAME` identifies the argument and must start with an uppercase letter.
- Name characters may contain uppercase letters, digits, and underscores.

Supported placeholder types:

| Placeholder       | C++ argument                  | Generated runtime value                           |
| ----------------- | ----------------------------- | ------------------------------------------------- |
| `{{STRING:NAME}}` | `const char*`                 | string                                            |
| `{{INT:NAME}}`    | `int32_t`                     | signed integer                                    |
| `{{UINT:NAME}}`   | `uint32_t`                    | unsigned integer                                  |
| `{{FLOAT:NAME}}`  | `float`                       | floating-point number                             |
| `{{BOOL:NAME}}`   | `bool`                        | `true` or `false`                                 |
| `{{COLOR:NAME}}`  | `uint32_t`                    | six-digit uppercase `#RRGGBB` color               |
| `{{STREAM:NAME}}` | `esptemplate::StreamCallback` | writes callback output to the same `Print` writer |

The same placeholder name may appear multiple times. Its argument is generated once and reused at every occurrence. A name used with two different types causes a build error.

`COLOR` formats the low 24 bits of its `uint32_t` argument as a CSS-style hexadecimal color. For example, `0xFF8800` renders as `#FF8800`; any higher bits are ignored.

## Render a template

Include the generated header and call the generated render function:

```cpp
#include <Arduino.h>
#include "html_templates.h"

void setup()
{
  Serial.begin(115200);

  render_INDEX_HTML(
    Serial,
    "Hanna",
    42
  );
}

void loop()
{
}
```

The generated function name is based on the template filename:

```text
web/index.html  ->  render_INDEX_HTML(...)
web/user_card.html  ->  render_USER_CARD_HTML(...)
```

Argument names are normalized to lowercase C++ parameters. For example:

```text
{{STRING:BODY}}  ->  const char* body
{{INT:COUNT}}    ->  int32_t count
{{UINT:SIZE}}    ->  uint32_t size
{{FLOAT:VALUE}}  ->  float value
{{BOOL:ACTIVE}}  ->  bool active
{{COLOR:ACCENT}} ->  uint32_t accent
{{STREAM:BODY}}  ->  esptemplate::StreamCallback body
```

### Compose templates with `STREAM`

Use a `STREAM` placeholder when one template should include content rendered by another template. For example, `layout.html` can contain:

```html
<h1>{{STRING:TITLE}}</h1>
<main>{{STREAM:CONTENT}}</main>
```

With an `article.html` template such as:

```html
<p>{{STRING:BODY}}</p>
```

pass its generated `stream_ARTICLE_HTML(...)` callback to the layout renderer:

```cpp
void renderPage(Print& writer, const char* title, const char* body)
{
  render_LAYOUT_HTML(writer, title, stream_ARTICLE_HTML(body));
}
```

Each generated `stream_<TEMPLATE>(...)` helper creates an `esptemplate::StreamCallback` that renders that template to the writer it receives. You can also pass a callable that writes to a `Print&` directly:

```cpp
render_LAYOUT_HTML(writer, "Notice", [](Print& output) {
  output.print("<strong>Live content</strong>");
});
```

This composes templates directly in the output stream instead of building an intermediate `String`. The callback is invoked synchronously during rendering; do not retain it for later use. Any variables it captures must remain alive until rendering finishes.

## Output destinations

Generated render functions accept any Arduino `Print` implementation, including `Serial`, `String`, `EthernetClient`, and `WiFiClient`:

```cpp
String output;
render_INDEX_HTML(output, "Hanna", 42);
```

Rendering writes output incrementally and calls `flush()` on the writer afterward.

### Stream an HTTP response

`HttpStream` adapts a connected Arduino client to `Print`, so a generated template can be streamed directly as an HTTP response without first assembling it in a `String`. It is available through `ESPTemplate.h`.

```cpp
void handleRoot()
{
  auto client = server.client();
  auto stream = esptemplate::HttpStream(client);
  render_INDEX_HTML(stream, "Hanna", 42);
}
```

Constructing `HttpStream` immediately writes an HTTP/1.1 status line and headers. By default, it responds with status `200` and content type `text/html`. You can supply a different status code and content type:

```cpp
esptemplate::HttpStream response(client, 404, "text/plain");
```

The stream sends a `Connection: close` header. Keep the client alive for the lifetime of the `HttpStream`: when the stream goes out of scope, its destructor flushes and stops the client. This makes a local stream in the request handler a convenient way to send the response and close the connection after rendering.

For complete access-point web server examples using ESPTemplate, see [ESP32](examples/esp32_webserver/README.md) and [ESP8266](examples/esp8266_webserver/README.md).

## Direct runtime API

Applications can also construct template tokens and values directly:

```cpp
static const esptemplate::TemplateToken tokens[] PROGMEM = {
  {.type = esptemplate::TokenType::Literal,
   {.literal = {0, 6}}},
  {.type = esptemplate::TokenType::Placeholder,
   {.placeholderIdx = 0}},
};

void renderValue(Print& writer)
{
  const char html[] PROGMEM = "Hello ";
  const esptemplate::TemplateValue values[] = {
    esptemplate::TemplateValue::string("Hanna")
  };

  esptemplate::render(
    writer,
    html,
    tokens,
    2,
    values,
    1
  );
}
```

`TemplateValue` factories are available for every supported type:

```cpp
esptemplate::TemplateValue::string("text");
esptemplate::TemplateValue::integer(-42);
esptemplate::TemplateValue::unsignedInteger(42);
esptemplate::TemplateValue::floating(3.14f);
esptemplate::TemplateValue::boolean(true);
esptemplate::TemplateValue::color(0xFF8800);
```

## Build behavior and limitations

- Only `.html` files directly inside the configured `templates` directory are discovered.
- HTML, CSS, and JavaScript are minified at build time.
- Static text and tokens are stored in flash with `PROGMEM`.
- Placeholder names must match `[A-Z][A-Z0-9_]*`.
- Unsupported or malformed placeholder syntax raises a build-time `ValueError`.
- Use unique filenames if you need distinct generated names. Replacing spaces or punctuation with underscores can produce duplicate macro names.

## License

This project is licensed under the MIT License. See [LICENSE](LICENSE) for more informations.

---

> [matteolutz.de](https://matteolutz.de) &nbsp;&middot;&nbsp;
> GitHub [@matteolutz](https://github.com/matteolutz) &nbsp;&middot;&nbsp;
> Email [info@matteolutz.de](mailto:info@matteolutz.de)
