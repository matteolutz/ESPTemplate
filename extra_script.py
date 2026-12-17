from pathlib import Path
import re
import json
import subprocess

Import("env")

try:
    import minify_html
except ImportError:
    result = env.Execute('"$PYTHONEXE" -m pip install minify-html')
    if result != 0:
        print("[ESPTemplate] Failed to install minify-html.")
        env.Exit(1)

    import minify_html


def required_config_key(config, key):
    if key not in config or not config[key]:
        raise ValueError(
            f"[ESPTemplate] Missing required configuration key: '{key}'"
        )
    return config[key]


# Supported placeholder types and their C++ equivalents
PLACEHOLDER_TYPES = {
    "STRING": ("const char* {name}", "string"),
    "INT": ("int32_t {name}", "integer"),
    "UINT": ("uint32_t {name}", "unsignedInteger"),
    "FLOAT": ("float {name}", "floating"),
    "BOOL": ("bool {name}", "boolean"),
    "COLOR": ("uint32_t {name}", "color"),
    "STREAM": ("esptemplate::StreamCallback {name}", "stream")
}

# Match {{TYPE:NAME}}
PLACEHOLDER_PATTERN = re.compile(
    r"\{\{(STRING|INT|UINT|FLOAT|BOOL|COLOR|STREAM):([A-Z][A-Z0-9_]*)\}\}"
)


def minify_html_file(file_path: Path):
    html = file_path.read_text(encoding="utf-8")

    return minify_html.minify(
        html,
        minify_js=True,
        minify_css=True,
        preserve_brace_template_syntax=True
    )


def make_delimiter(contents: str):
    delimiter = "esptemplate"

    while ")" + delimiter + '"' in contents:
        delimiter += "_"

    return delimiter


def make_macro_name(file_path: Path):
    name = file_path.stem.upper()
    name = re.sub(r"[^A-Z0-9]", "_", name)

    if name and name[0].isdigit():
        name = "_" + name

    return f"{name}_HTML"


def make_argument_name(name: str):
    return name.lower()


def parse_template(html: str):
    """
    Returns:
        clean_html: HTML with placeholders removed
        tokens: list of generated template tokens
        placeholders: ordered list of unique placeholders
    """

    clean_html = ""
    tokens = []
    placeholders = {}

    offset = 0
    last_end = 0

    matches = list(PLACEHOLDER_PATTERN.finditer(html))

    for match in matches:

        placeholder_type = match.group(1)
        placeholder_name = match.group(2)

        # Check for duplicate placeholder declarations
        if placeholder_name in placeholders:
            if placeholders[placeholder_name] != placeholder_type:
                raise ValueError(
                    f"[ESPTemplate] Placeholder '{placeholder_name}' "
                    f"has conflicting types."
                )
        else:
            placeholders[placeholder_name] = placeholder_type

        # Static HTML before placeholder
        literal = html[last_end:match.start()]

        if literal:
            encoded = literal.encode("utf-8")

            tokens.append({
                "type": "LITERAL",
                "offset": offset,
                "length": len(encoded),
                "argument": 0
            })

            clean_html += literal
            offset += len(encoded)

        # Dynamic placeholder
        argument_index = list(placeholders.keys()).index(placeholder_name)

        tokens.append({
            "type": "VALUE",
            "offset": 0,
            "length": 0,
            "argument": argument_index
        })

        last_end = match.end()

    # Remaining static HTML
    literal = html[last_end:]

    if literal:
        encoded = literal.encode("utf-8")

        tokens.append({
            "type": "LITERAL",
            "offset": offset,
            "length": len(encoded),
            "argument": 0
        })

        clean_html += literal

    # Detect malformed or unsupported placeholders
    if "{{" in clean_html or "}}" in clean_html:
        print(
            "[ESPTemplate] Invalid placeholder syntax found in template."
        )

    return clean_html, tokens, placeholders


def generate_render_function(macro_name, tokens, placeholders):

    function_name = f"render_{macro_name}"

    arguments = []
    values = []

    for name, placeholder_type in placeholders.items():

        cpp_type, factory = PLACEHOLDER_TYPES[placeholder_type]
        argument_name = make_argument_name(name)

        arguments.append(
            cpp_type.format(name=argument_name)
        )

        values.append(
            f"esptemplate::TemplateValue::{factory}({argument_name})"
        )

    signature = ", ".join(["Print& writer"] + arguments)

    code = f"\ninline void {function_name}({signature})\n{{\n"

    if values:
        code += "  const esptemplate::TemplateValue values[] = {\n"

        for value in values:
            code += f"    {value},\n"

        code += "  };\n"

    token_count = len(tokens)

    code += f"""
  esptemplate::render(
    writer,
    {macro_name},
    {macro_name}_TOKENS,
    {token_count},
    {"values" if values else "nullptr"},
    {len(values)}
  );
}}

#define stream_{macro_name}(...) [&](Print &writer) {{ {function_name}(writer, __VA_ARGS__); }}
"""

    return code


def generate_token_table(macro_name, tokens):

    token_name = f"{macro_name}_TOKENS"

    code = f"\nstatic const esptemplate::TemplateToken {token_name}[] PROGMEM = {{\n"

    if not tokens:
        code += "  {.type = esptemplate::TokenType::Literal, .literal = {0, 0}},\n"

    for token in tokens:

        if token["type"] == "LITERAL":
            code += f"  {{.type = esptemplate::TokenType::Literal, {{.literal = {{{token['offset']}, {token['length']}}}}}}},\n"

        else:
            code += f"  {{.type = esptemplate::TokenType::Placeholder, {{.placeholderIdx = {token['argument']}}}}},\n"

    code += "};\n"

    return code


# --------------------------------------------------
# PlatformIO configuration
# --------------------------------------------------

config_path = env.GetProjectOption("esptemplate-config", False)
if config_path:
    # project_src_dir = Path(env.subst("$PROJECT_SRC_DIR"))
    project_include_dir = Path(env.subst("$PROJECT_INCLUDE_DIR"))
    project_root_dir = Path(env.subst("$PROJECT_DIR"))

    config = json.load(
        open(project_root_dir / config_path, "r", encoding="utf-8"))

    rel_template_dir = required_config_key(config, "templates")
    template_dir = project_root_dir / str(rel_template_dir)

    env["TEMPLATE_DIR"] = str(template_dir)

    out_file_path = project_include_dir / "html_templates.h"

    template_files = sorted(template_dir.glob("*.html"))

    if config.get("preScript", None):
        print("[ESPTemplate] Running preScript")
        env.SConscript(project_root_dir /
                       Path(config["preScript"]), exports="env")

    with out_file_path.open("w", encoding="utf-8") as out_file:

        out_file.write(
            "// This file was automatically generated by ESPTemplate ((C) 2026 Matteo Lutz).\n"
            "// Do not edit this file directly.\n\n"
            f"// Generated from templates in: $PROJECT_SRC_DIR/{rel_template_dir}\n\n"
        )

        out_file.write(
            "#ifndef HTML_TEMPLATES_H\n"
            "#define HTML_TEMPLATES_H\n\n"
            "#include <Arduino.h>\n"
            "#include <ESPTemplate.h>\n\n"
        )

        generated_names = set()

        for file in template_files:

            print(f"[ESPTemplate] Processing template: {file.name}")

            minifier = config.get("htmlMinifier", None)
            if minifier:
                html_contents = subprocess.check_output(
                    minifier.format(file=str(file)),
                    shell=True, text=True
                ).strip()
            else:
                html_contents = minify_html_file(file)

            clean_html, tokens, placeholders = parse_template(
                html_contents
            )

            delimiter = make_delimiter(clean_html)
            macro_name = make_macro_name(file)

            if macro_name in generated_names:
                raise ValueError(
                    f"[ESPTemplate] Duplicate template name: {macro_name}"
                )

            generated_names.add(macro_name)

            out_file.write(f"// Template: {file.name}\n")

            # Generate HTML in PROGMEM
            out_file.write(
                f"static const char {macro_name}[] PROGMEM = "
                f'R"{delimiter}({clean_html}){delimiter}";\n'
            )

            # Generate token table
            out_file.write(
                generate_token_table(macro_name, tokens)
            )

            # Generate render function
            out_file.write(
                generate_render_function(
                    macro_name,
                    tokens,
                    placeholders
                )
            )

            out_file.write("\n")

        out_file.write("#endif // HTML_TEMPLATES_H\n")

    print(f"[ESPTemplate] Generated templates: {out_file_path}")
