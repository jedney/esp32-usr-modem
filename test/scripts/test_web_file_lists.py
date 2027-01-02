"""The web file list is kept in several places; they must name the same files.

- scripts/build_web.py        what goes into the LittleFS image
- lib/hw/src/web_service.cpp  what the modem serves
- the pages themselves        what index.html, login.html, the style sheets and modules load
- scripts/make_preview.py     the modules inlined into web/preview.html
- test/e2e/test_web.py        the assets the end-to-end test expects behind the login

Only what the login page loads may be served before login.
"""
import importlib.util
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / "web" / "src"
VENDOR = ROOT / "web" / "vendor"


def built_files():
    path = ROOT / "scripts" / "build_web.py"
    spec = importlib.util.spec_from_file_location("build_web_under_test", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return set(module.web_files(ROOT))


def asset_table():
    """Served name -> True if the modem serves it before login."""
    text = (ROOT / "lib" / "hw" / "src" / "web_service.cpp").read_text(encoding="utf-8")
    block = text[text.index("static const Asset assets[]"):]
    block = block[: block.index("};")]
    return {m.group(1).lstrip("/"): m.group(2) == "true"
            for m in re.finditer(r'\{"(/[^"]+)",\s*"[^"]+",\s*(true|false)\}', block)}


def served_files():
    return set(asset_table())


def source_for(name):
    for folder in (SRC, VENDOR):
        if (folder / name).exists():
            return folder / name
    raise AssertionError(f"{name} is not in web/src or web/vendor")


def loaded_files(page="index.html"):
    """Everything a page can load, found by following its HTML, style sheets and imports."""
    found = set()
    todo = []
    html = (SRC / page).read_text(encoding="utf-8")
    for match in re.finditer(r'(?:src|href)="([^":/][^":]*\.(?:js|mjs|css|png))"', html):
        todo.append(match.group(1))
    while todo:
        name = todo.pop()
        if name in found:
            continue
        found.add(name)
        if not name.endswith((".css", ".js", ".mjs")):
            continue  # fonts and other binary files load nothing
        text = source_for(name).read_text(encoding="utf-8")
        if name.endswith(".css"):
            todo += re.findall(r"url\('([^'/:]+)'\)", text)
        elif not name.startswith("xterm"):  # vendored bundle: its own imports are not ours
            todo += re.findall(r"""from\s+'\./([^']+)'""", text)
            todo += re.findall(r"""import\('\./([^']+)'\)""", text)
    return found


def test_build_list_and_served_list_name_the_same_files():
    assert built_files() == served_files()


def test_every_file_the_page_loads_is_built_and_served():
    loaded = loaded_files()
    assert "app.js" in loaded and "upload_flow.js" in loaded and "demo.js" in loaded
    assert loaded - built_files() == set(), "loaded by the page but not built"
    assert loaded - served_files() == set(), "loaded by the page but not served"


def test_nothing_is_built_that_the_page_never_loads():
    # The two pages are loaded by the browser itself.
    loaded = loaded_files() | loaded_files("login.html")
    assert built_files() - loaded == {"index.html", "login.html"}


def test_only_the_login_page_and_what_it_loads_are_served_before_login():
    public = {name for name, open_ in asset_table().items() if open_}
    assert public == loaded_files("login.html") | {"login.html"}
    assert "login.js" in public and "usr-logo.png" in public
    assert not {"index.html", "app.js", "ui-commands.js", "xterm.mjs"} & public


def test_preview_inlines_every_module_the_page_imports():
    text = (ROOT / "scripts" / "make_preview.py").read_text(encoding="utf-8")
    modules = {name for name in loaded_files() if name.endswith((".js", ".mjs"))}
    for name in modules:
        assert f'"{name}"' in text or f"'./{name}'" in text or f"(SRC / \"{name}\")" in text or \
            f"VENDOR / \"{name}\"" in text, f"make_preview.py does not inline {name}"


def test_end_to_end_asset_check_names_only_files_that_are_served():
    text = (ROOT / "test" / "e2e" / "test_web.py").read_text(encoding="utf-8")
    block = text[text.index("def test_assets_require_session"):]
    block = block[: block.index("for path in", block.index("for path in") + 1)]
    named = {m.group(1).lstrip("/") for m in re.finditer(r'"(/[a-z_\-]+\.(?:js|png))"', block)}
    assert named, "no assets found in the end-to-end test"
    assert named <= served_files()
    assert "upload_flow.js" in named
    assert "ui-commands.js" in named
    assert {"idle.js", "toast.js"} <= named
    assert "usr-logo.png" in named


def test_preview_modules_have_no_unresolved_relative_imports(tmp_path):
    import base64
    import json
    import runpy
    preview = tmp_path / "preview.html"
    runpy.run_path(str(ROOT / "scripts/make_preview.py"))["main"](preview)
    html = preview.read_text(encoding="utf-8")
    match = re.search(r'<script type="importmap">(.*?)</script>', html)
    imports = json.loads(match[1])["imports"]
    assert "usr-ui-commands" in imports
    assert {"usr-idle", "usr-toast"} <= imports.keys()
    for name, url in imports.items():
        source = base64.b64decode(url.split(",", 1)[1]).decode()
        assert not re.search(r"(?:from|import)\s*['\"]\./", source), name
    login = (tmp_path / "preview-login.html").read_text(encoding="utf-8")
    assert 'action="/api/login"' in login
    assert "'./status.js'" not in login
    assert 'src="login.js"' not in login and 'href="style.css"' not in login
