"""Check application-owned UI/error strings and the bilingual manual contract."""
from pathlib import Path
import json
import re

ROOT = Path(__file__).resolve().parents[1]
STRING = r'"(?:\\.|[^"\\])*"'
sources = {path.name: path.read_text(encoding='utf-8') for path in (ROOT/'src').glob('*.cpp') if path.name!='cli.cpp'}
for name in ('trash_errors.hpp', 'trash_journal.hpp'):
    sources[name]=(ROOT/'src'/name).read_text(encoding='utf-8')
catalog = {}
for text in sources.values():
    for block in re.findall(r'registerTranslations\("fr",\s*\{(.*?)\}\s*\);', text, re.S):
        for key, value in re.findall(r'\{\s*(' + STRING + r')\s*,\s*(' + STRING + r')\s*\}', block):
            key, value = json.loads(key), json.loads(value)
            assert value.strip(), f'Empty French translation: {key}'
            assert key not in catalog or catalog[key] == value, f'Conflicting translation: {key}'
            catalog[key] = value
required = set()
for name, text in sources.items():
    if name in ('app.cpp', 'trash_ui.cpp', 'assistant_ui.cpp', 'access_repair_ui.cpp'):
        required.update(json.loads(value) for value in re.findall(r'\b(?:translated|trLabel|tr|t|label|action|reason)\(\s*(' + STRING + r')', text))
    required.update(json.loads(value).rstrip() for value in re.findall(r'throw std::\w+\(\s*(' + STRING + r')', text))
    if name == 'trash.cpp':
        required.update(json.loads(value) for value in re.findall(r'check\([^;\n]+,\s*(' + STRING + r')\)', text))
    if name == 'trash_journal.hpp':
        required.update(json.loads(value) for value in re.findall(r'\bfail\(\s*(' + STRING + r')',text))
    if name == 'trash_errors.hpp':
        required.update(json.loads(value) for value in re.findall(r'describe\(Problem::\w+,\s*(' + STRING + r')',text))
    if name == 'trash_ui.cpp':
        filters=re.search(r'const char\* filters\[\]=\{(.*?)\};',text,re.S).group(1)
        required.update(json.loads(value) for value in re.findall(STRING,filters))
    if name in ('trash_ui.cpp', 'trash_errors.hpp'):
        required.update(json.loads(value) for value in re.findall(r'\breturn\s+(' + STRING + r')',text) if value!='"-"')
required.update(('Tasks & Recycle Bin', 'Task', 'Ready', 'Scanning', 'Completed', 'Cancelled', 'Failed', 'Limit reached',
                 'Pending recycling', 'Restore queued', 'Cancelling', 'Recycling / restoring', 'In Recycle Bin', 'Restored',
                 'Unavailable', 'Interrupted', 'Recycle Bin worker failed', 'Navy', 'Mid grey', 'Light grey', 'Amber night', 'Violet'))
missing = sorted(required - catalog.keys())
assert not missing, 'Missing French strings: ' + ', '.join(missing)
header = (ROOT / 'src/app.hpp').read_text(encoding='utf-8')
assert 'language_ = "en"' in header, 'English must be the application default'
assert 'value.value("language",std::string("en"))' in sources['app.cpp']
assert 'set_language(language_);' in sources['app.cpp']
config = json.loads((ROOT / '.CyDocBuild/cydoc.config.json').read_text(encoding='utf-8'))
assert config['defaultLocale'] == 'en'
assert {locale['code'] for locale in config['locales']} == {'en', 'fr'}
assert all((ROOT / f'.CyDocBuild/manual/{locale}/overview.md').is_file() for locale in ('en', 'fr'))
print(f'PASS: {len(catalog)} French entries, {len(required)} UI/error keys covered, English default, EN/FR manual locales.')
