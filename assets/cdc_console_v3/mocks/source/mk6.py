"""Two scale views of the paired Kestrel hand controls."""
from mk4 import CACHE, HERE, VIEWS as SHARED_VIEWS, render_views

DEST = HERE.parent / 'kestrel_06'
VIEWS = {
    **SHARED_VIEWS,
    'pair': ('12_pair', 'PAIRED GRIPS    /    SEAT', 'LEFT    COUNTER      RIGHT    AIM'),
}
DEFAULT_VIEWS = ('seated', 'pair')

if __name__ == '__main__':
    render_views('V', '06', DEST, DEFAULT_VIEWS, catalog=VIEWS)
