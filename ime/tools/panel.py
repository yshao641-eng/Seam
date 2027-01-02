"""Recreate the native installer panel with librsvg and GdkPixbuf on Linux."""
import ctypes as c
import ctypes.util as lib
from pathlib import Path

a=Path(__file__).resolve().parents[1]/'assets'
def build():
    svg=c.CDLL(lib.find_library('rsvg-2'))
    pix=c.CDLL(lib.find_library('gdk_pixbuf-2.0'))
    svg.rsvg_handle_new_from_file.restype=c.c_void_p
    source=svg.rsvg_handle_new_from_file(bytes(a/'setup-panel.svg'),None)
    if not source:raise RuntimeError('Cannot read installer artwork')
    svg.rsvg_handle_get_pixbuf.restype=c.c_void_p
    buffer=svg.rsvg_handle_get_pixbuf(c.c_void_p(source))
    if not buffer or not pix.gdk_pixbuf_save(c.c_void_p(buffer),bytes(a/'setup-panel.bmp'),b'bmp',None,None):
        raise RuntimeError('Could not save bitmap')
if __name__=='__main__':build()
