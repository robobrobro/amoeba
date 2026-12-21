import os
import subprocess
import sys

# The Python binding is documented with autodoc, so it must be importable
sys.path.insert(0, os.path.abspath('../python'))


def _git_describe():
    """Identify the commit being documented, or None outside a git checkout."""
    root = os.path.realpath('..')

    def git(*args):
        return subprocess.run(['git', '-C', root, *args], capture_output=True,
                              text=True, check=True).stdout.strip()

    try:
        # don't describe some other repository that merely contains the sources
        if os.path.realpath(git('rev-parse', '--show-toplevel')) != root:
            return None
        return git('describe', '--tags', '--always', '--dirty')
    except (OSError, subprocess.CalledProcessError):
        return None


project = 'amoeba'
# The docs are published from the default branch, so identify them by commit.
# AMOEBA_VERSION is the Meson project version, used outside a git checkout.
release = _git_describe() or os.environ.get('AMOEBA_VERSION') or 'unknown'
version = release
highlight_language = 'c'
extensions = ['breathe', 'sphinx.ext.autodoc']
breathe_projects_source = {'amoeba': ('../include', ['amoeba.h'])}
breathe_show_include = False
templates_path = ['_templates']
html_theme = 'furo'
# Without this the title is "<project> documentation"
html_title = project
autodoc_member_order = 'bysource'
