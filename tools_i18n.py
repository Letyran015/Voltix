# -*- coding: utf-8 -*-
# Remplit les Voltix_<langue>.ts à partir du fichier produit par lupdate et de tools_i18n_data.py
import sys, re, xml.etree.ElementTree as ET
from tools_i18n_data import T
from tools_i18n_lib1 import L as L1
from tools_i18n_lib2 import L as L2
from tools_i18n_lib3 import L as L3
from tools_i18n_lib4 import L as L4
from tools_i18n_ui1 import U as U1
from tools_i18n_ui2 import U as U2
from tools_i18n_ui3 import U as U3
from tools_i18n_ui4 import U as U4
from tools_i18n_ui5 import U as U5
from tools_i18n_ui6 import U as U6, E as EM6
from tools_i18n_ui7 import U as U7, E as EM7
EM = EM6 + EM7
LANGS = ["en","es","de","it","pt","zh_CN","ar"]
tab = {r[0]: r[1:] for r in T + U1 + U2 + U3 + U4 + U5 + U6 + U7}   # fenêtre, schéma, automate, banc
lib = {r[0]: r[1:] for r in L1 + L2 + L3 + L4}   # contexte « Lib » : bibliothèque
em = {**tab, **{r[0]: r[1:] for r in EM}}         # contexte « Em » : laboratoires
src = sys.argv[1]; missing = set()
for i, lang in enumerate(LANGS):
    tree = ET.parse(src); root = tree.getroot(); root.set("language", lang); root.set("sourcelanguage", "fr_FR")
    for ctx in root.iter("context"):
      table = {"Lib": lib, "Em": em}.get(ctx.find("name").text, tab)
      for m in ctx.iter("message"):
        s = m.find("source").text or ""; tr = m.find("translation")
        if s in table:
            tr.text = table[s][i]; tr.attrib.pop("type", None)
        else:
            missing.add(s); tr.set("type", "unfinished")
    ET.indent(tree)
    with open(f"Voltix_{lang}.ts", "w", encoding="utf-8", newline="\r\n") as f:
        f.write('<?xml version="1.0" encoding="utf-8"?>\n<!DOCTYPE TS>\n'); f.write(ET.tostring(root, encoding="unicode")); f.write("\n")
print("manquants:", len(missing)); [print(repr(s)) for s in sorted(missing)]

# lib_i18n.h : liste des textes de la bibliothèque pour lupdate (QT_TRANSLATE_NOOP, contexte « Lib »)
def esc(s): return s.replace('\\', '\\\\').replace('"', '\\"')
out = ['// Fichier généré par tools_i18n.py - ne pas modifier à la main.',
       '// Noms des groupes et des composants de la bibliothèque, à traduire (contexte « Lib »).',
       "// Ce fichier n'est pas utilisé par le code : il sert seulement à lupdate pour garder ces textes dans les .ts.",
       '#pragma once', '#include <QtGlobal>', '', '[[maybe_unused]] static const char *const kLibTexts[] = {']
out += ['    QT_TRANSLATE_NOOP("Lib", "%s"),' % esc(k) for k in lib]
out += ['};', '']
open('lib_i18n.h', 'w', encoding='utf-8').write('\n'.join(out))

# emlab_i18n.h : même principe pour le laboratoire (contexte « Em », textes appelés par L("...") dans le code)
out = ['// Fichier généré par tools_i18n.py - ne pas modifier à la main.',
       "// Textes des laboratoires, à traduire (contexte « Em ») : sert seulement à lupdate.",
       '#pragma once', '#include <QtGlobal>', '', '[[maybe_unused]] static const char *const kEmTexts[] = {']
out += ['    QT_TRANSLATE_NOOP("Em", "%s"),' % esc(k) for k in [r[0] for r in EM] + ["Copier", "Courant"]]
out += ['};', '']
open('emlab_i18n.h', 'w', encoding='utf-8', newline='\n').write('\n'.join(out))
