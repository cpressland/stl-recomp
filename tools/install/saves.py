"""Expose Legacy 1.2's own mission saves without enabling other developer UI."""
from pathlib import Path
import xml.etree.ElementTree as ET

OUTPUTS = ('stlsav.cfg', 'ui/stl_menu.xml', 'ui/stl_ctrl.xml', 'ui/stl_pause.xml')


def generate(folder):
    folder = Path(folder)
    ui = folder / 'ui'
    menu = ET.parse(ui / 'mainmenu.xml')
    controls = ET.parse(ui / 'controls.xml')
    pause = ET.parse(ui / 'ingameoptions.xml')
    controls.find(".//OptionsMode[@name='InGameOptionsMenu']").set('file', 'stl_pause.xml')

    # FullSave sends both events. Keep the native load/save handlers and
    # their availability checks, without the mission picker or free camera.
    for tree, event, extra in ((menu, 'ShowDevSaveLoad', 'AllMissionsButton'),
                               (pause, 'DeveloperSaveLoad', 'FreeCam')):
        actions = tree.find('.//' + event)
        actions.remove(actions.find(f"UI_SEND[@name='{extra}']"))

    campaigns = menu.find(".//StandardContainer[@name='AvailableCampaigns']/Children")
    campaigns.find("StandardButton[@name='Previous']/Properties/Region").set('y', '240')
    screen = menu.find(".//StandardContainer[@name='CampaignScreen']")
    screen.find(".//StandardContainer[@name='MissionListContainer']/Properties/Region").set('x', '-800')
    details = screen.find(".//StandardContainer[@name='MissionDetails']")
    details.find('Properties/Region').attrib.update(yDef='min', y='590')
    # The retail game fills this field with a literal "[Mission Time]".
    details.find(".//StandardPureText[@name='MissionTime']/Properties").set('visible', 'false')

    window = pause.find(".//StandardContainer[@name='OptionsWindow']/Children")
    window.find("StandardSprite[@name='Back']/Properties/Region").set('v', '580')
    for name, y in (('SaveGame', 200), ('Abort', 300), ('Exit', 400)):
        window.find(f"StandardButton[@name='{name}']/Properties/Region").set('y', str(y))

    config = (folder / 'config.cfg').read_bytes() + b'\r\ncfg_FullSave = 1\r\n'
    files = [config] + [ET.tostring(t.getroot(), encoding='windows-1252', xml_declaration=True)
                        for t in (menu, controls, pause)]
    for name, data in zip(OUTPUTS, files):
        path = folder / name
        if not path.exists() or path.read_bytes() != data:
            tmp = path.with_suffix(path.suffix + '.new')
            tmp.write_bytes(data)
            tmp.replace(path)
