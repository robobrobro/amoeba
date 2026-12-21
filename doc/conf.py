import os
import sys

# The Python binding is documented with autodoc, so it must be importable
sys.path.insert(0, os.path.abspath('../python'))

project = 'amoeba'
highlight_language = 'c'
extensions = ['breathe', 'sphinx.ext.autodoc']
breathe_projects_source = {'amoeba': ('../include', ['amoeba.h'])}
breathe_show_include = False
templates_path = ['_templates']
html_theme = 'furo'
autodoc_member_order = 'bysource'
