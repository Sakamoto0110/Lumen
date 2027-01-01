"""Render only the Kestrel views with the revised hand controls by default."""
from mk4 import CACHE, HERE, VIEWS, render_views

DEST = HERE.parent / 'kestrel_05'
DEFAULT_VIEWS = ('right', 'left', 'grip', 'seated', 'quad', 'bridge', 'port', 'starboard')

if __name__ == '__main__':
    render_views('U', '05', DEST, DEFAULT_VIEWS)
