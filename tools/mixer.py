"""Ask the mixer of Windows how loud each process is."""


def peaks():
    """For each process that the mixer of the default device knows, how loud it is now. None without a device."""
    import ctypes as ct
    import uuid
    ole = ct.OleDLL("ole32")

    def guid(text):
        return (ct.c_byte*16).from_buffer_copy(uuid.UUID(text).bytes_le)

    def call(thing, slot, *arguments):
        kinds = [ct.c_void_p if isinstance(a, (ct.Array, type(None))) else type(a) if isinstance(a, ct._SimpleCData) else ct.c_void_p
                 for a in arguments]
        table = ct.cast(ct.cast(thing, ct.POINTER(ct.c_void_p))[0], ct.POINTER(ct.c_void_p))
        return ct.WINFUNCTYPE(ct.HRESULT, ct.c_void_p, *kinds)(table[slot])(thing, *arguments)

    def get(thing, slot, *arguments):
        out = ct.c_void_p()
        call(thing, slot, *arguments, ct.byref(out))
        held.append(out)
        return out
    held, found = [], {}
    ole.CoInitializeEx(None, 0)
    try:
        maker = ct.c_void_p()
        ole.CoCreateInstance(guid("BCDE0395-E52F-467C-8E3D-C4579291692E"), None, 1, guid("A95664D2-9614-4F35-A746-DE8DB63617E6"), ct.byref(maker))
        held.append(maker)
        try:
            device = get(maker, 4, ct.c_int(0), ct.c_int(0))
        except OSError as error:
            if error.winerror & 0xFFFFFFFF == 0x80070490:  # none is there
                return None
            raise
        sessions = get(get(device, 3, guid("77AA99A0-1BD6-484F-8BC7-2C654C9A9B6F"), ct.c_uint32(1), None), 5)
        count = ct.c_int()
        call(sessions, 3, ct.byref(count))
        for i in range(count.value):
            session = get(sessions, 4, ct.c_int(i))
            process, peak = ct.c_uint32(), ct.c_float()
            call(get(session, 0, guid("BFB7FF88-7239-4FC9-8FA2-07C950BE9C6D")), 14, ct.byref(process))
            call(get(session, 0, guid("C02216F6-8C67-4B5B-9D00-D008E73E0064")), 3, ct.byref(peak))
            found[process.value] = max(peak.value, found.get(process.value, 0))
        return found
    finally:
        for thing in reversed(held):
            table = ct.cast(ct.cast(thing, ct.POINTER(ct.c_void_p))[0], ct.POINTER(ct.c_void_p))
            ct.WINFUNCTYPE(ct.c_ulong, ct.c_void_p)(table[2])(thing)
        ole.CoUninitialize()
