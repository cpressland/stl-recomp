"""Generate private language resources from the installed English DVD files."""
from copy import deepcopy
import json
import re
import xml.etree.ElementTree as ET
from pathlib import Path

CATALOG = Path(__file__).with_name('fr.json')
TABLES = ('Dynamic_Localized_Strings', 'Objectives_Localized_Strings', 'LabelMap')
MENUS = {(active, selected): f'ui/options_{active}{selected}.xml'
         for active in ('en', 'fr') for selected in ('en', 'fr')}
OUTPUTS = tuple(f'{name}_FR.xml' for name in TABLES) + tuple(MENUS.values())
FORMAT = re.compile(r'%(?:%|[.0-9]*[A-Za-z])')


def menu(source, active, selected):
    fr = active == 'fr'
    root = ET.parse(source)
    rows = root.find(".//StandardContainer[@name='TutorialSelectionCont']/..")
    row = deepcopy(rows.find("StandardContainer[@name='TutorialSelectionCont']"))
    row.set('name', 'LanguageSelectionCont')
    row.find('Properties/Region').set('y', '550')
    rows.append(row)
    title = row.find('Children/StandardPureText')
    title.set('name', 'LanguageTitle')
    title.find('Properties').set('label', 'Langue' if fr else 'Language')
    selector = row.find('Children/StandardScrollList')
    selector.set('name', 'LanguageSelection')
    selector.find('Properties').set('wrap', 'false')
    nav = selector.find('Properties/Navigation')
    nav.find('up').text = 'YAxisInversionSetting'
    nav.find('down').text = 'Previous'
    rows.find(".//StandardScrollList[@name='YAxisInversionSetting']/Properties/Navigation/down").text = 'LanguageSelection'
    root.find(".//StandardButton[@name='Previous']/Properties/Navigation/up").text = 'LanguageSelection'

    # The native scroll list starts on its first item.
    choices = [('EN', 'English'), ('FR', 'Français')]
    if selected == 'fr':
        choices.reverse()
    items = selector.find('Children')
    items.clear()
    for code, label in choices:
        item = ET.SubElement(items, 'StandardPureText', name='Language'+code, template='ListItem')
        ET.SubElement(item, 'Properties', label=label)
        action = ET.SubElement(ET.SubElement(item, 'Events'), 'DoAction')
        ET.SubElement(action, 'STL_LANGUAGE_'+code)
        status = ET.SubElement(action, 'UI_SEND', name='LanguageStatus')
        message = 'Au prochain démarrage' if fr else 'On next launch'
        ET.SubElement(status, 'UI_SET_TEXT', val=message if code.lower() != active else '')
    status = ET.SubElement(row.find('Children'), 'StandardPureText', name='LanguageStatus')
    props = ET.SubElement(status, 'Properties', font='default', align='CENTER', label='')
    ET.SubElement(props, 'Region', x='0', y='100', u='0', v='0', xDef='center', yDef='min', uDef='len', vDef='len')
    ET.SubElement(props, 'Color', r='180', g='220', b='255', a='255')
    return ET.tostring(root.getroot(), encoding='windows-1252', xml_declaration=True)


def generate(folder):
    folder = Path(folder)
    translations = json.loads(CATALOG.read_text(encoding='utf8'))
    outputs = {}
    for table in TABLES:
        root = ET.parse(folder / (table+'_EN.xml'))
        for e in root.findall('Entry'):
            key = e.attrib['id']
            old = e.text or ''
            if not old.strip() or key not in translations:
                continue
            new = translations[key]
            if not new or FORMAT.findall(old) != FORMAT.findall(new):
                raise ValueError(f'Check translation of {key}')
            e.text = old[:len(old)-len(old.lstrip())] + new + old[len(old.rstrip()):]
        outputs[table+'_FR.xml'] = ET.tostring(root.getroot(), encoding='windows-1252', xml_declaration=True)
    for (active, selected), name in MENUS.items():
        outputs[name] = menu(folder / 'ui/gameSettings.xml', active, selected)
    for name, data in outputs.items():
        path = folder / name
        if not path.exists() or path.read_bytes() != data:
            tmp = path.with_suffix('.xml.new')
            tmp.write_bytes(data)
            tmp.replace(path)


if __name__ == '__main__':
    import sys
    generate(sys.argv[1])
