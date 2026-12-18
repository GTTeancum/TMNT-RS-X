"""Prep-only stock local MenuMove projection from one decoded Menu PBN payload.

No file I/O, runtime ABI, or CLI. The caller owns verified content binding and
raw-deflate decoding, and still has to verify stock active (not custom) input.
"""

from math import isfinite
from struct import unpack_from
from typing import NamedTuple


class MenuMoveFormatError(ValueError):
    pass


class MenuMoveRow(NamedTuple):
    deadzone: float
    initial_delay: float
    repeat_delay: float


class _Input(NamedTuple):
    combo: int
    deadzone: float
    joy_left_axis: int
    joy_right_axis: int
    joy_left_button: int
    joy_right_button: int
    input_id: int
    smooth: bool
    source: int
    swap_ab: bool


class _Reader:
    def __init__(self, payload: bytes):
        self.data = memoryview(payload)
        self.pos = 0

    def fail(self, description):
        raise MenuMoveFormatError(f"{description} at byte {self.pos}")

    def take(self, size):
        if size < 0 or size > len(self.data) - self.pos:
            self.fail("truncated PBN")
        start = self.pos
        self.pos += size
        return self.data[start:self.pos]

    def i32(self):
        return unpack_from("<i", self.take(4))[0]

    def f32(self):
        return unpack_from("<f", self.take(4))[0]

    def boolean(self):
        value = self.take(1)[0]
        if value not in (0, 1):
            self.fail("invalid boolean")
        return bool(value)

    def string(self):
        length = 0
        for shift in (0, 7, 14, 21, 28):
            octet = self.take(1)[0]
            if shift == 28 and octet > 7:
                self.fail("invalid .NET string length")
            length |= (octet & 127) << shift
            if not octet & 128:
                try:
                    return bytes(self.take(length)).decode("utf-8", errors="strict")
                except UnicodeDecodeError:
                    self.fail("invalid UTF-8 string")
        self.fail("invalid .NET string length")

    def count(self):
        value = self.i32()
        if not 0 <= value <= 256:
            self.fail("unsupported count")
        return value

    def typed(self, name):
        actual = self.string()
        expected = "ParisSerializer." + name + "ReadWriter"
        if actual != expected:
            self.fail(f"expected {expected}, got {actual!r}")

    def base_action(self):
        # BaseInputActionReadWriter: type, alternate action name, name.
        return self.i32(), self.string(), self.string()

    def input_data(self):
        self.typed("InputData")
        return _Input(self.i32(), self.f32(), self.i32(), self.i32(),
                      self.i32(), self.i32(), self.i32(), self.boolean(),
                      self.i32(), self.boolean())


# The outgoing order is the stock direction-ID initialization order and the
# MARVEL_MENU_* order, not serialization order of scalar records.
_NAMES = ("MenuMoveUp", "MenuMoveDown", "MenuMoveLeft", "MenuMoveRight")
_STOCK_IDS = ((21, 13, 38), (22, 14, 40), (23, 15, 37), (24, 16, 39))
_PLAIN = "ParisSerializer.InputActionReadWriter"
_HELD = "ParisSerializer.HeldInputActionReadWriter"


def project_stock_menu_move(payload: bytes) -> tuple[MenuMoveRow, ...]:
    """Return (Up, Down, Left, Right), preserving authored binary32 values.

    Accept only the stock local-pad MenuMove control shape. Detect file-level
    mapping deviations; caller still proves effective game actions are the
    same defaults before writing/passing these scalars to a consumer.
    """
    r = _Reader(payload)
    r.typed("InputActionSet")
    actions = {}
    for _ in range(r.count()):
        tag = r.string()
        if tag not in (_PLAIN, _HELD):
            r.fail(f"unsupported scalar action type {tag!r}")
        kind, alternate, name = r.base_action()
        if not name or name in actions:
            r.fail("empty or duplicate scalar action name")
        rows = tuple(r.input_data() for _ in range(r.count()))
        timings = (r.f32(), r.f32()) if tag == _HELD else None
        actions[name] = kind, alternate, rows, timings

    direction_bindings = {}
    for _ in range(r.count()):
        r.typed("InputDirectionAction")
        kind, alternate, name = r.base_action()
        if not name or name in direction_bindings:
            r.fail("empty or duplicate direction action name")
        refs = tuple(r.string() for _ in range(r.count()))
        direction_bindings[name] = kind, alternate, refs

    if r.string() != "Menu":
        r.fail("expected Menu action-set root name")
    if r.pos != len(r.data):
        r.fail("unconsumed action-set suffix")
    if direction_bindings.get("MenuMove") != (0, "", _NAMES):
        r.fail("unsupported MenuMove logical binding or order")

    result = []
    for name, ids in zip(_NAMES, _STOCK_IDS):
        action = actions.get(name)
        if action is None:
            r.fail(f"missing {name}")
        kind, alternate, rows, timings = action
        if kind != 0 or alternate or timings is None or len(rows) != 3:
            r.fail(f"{name} is not stock HeldInputAction")
        for row, source, expected_id in zip(rows, (0, 1, 2), ids):
            if (row.source != source or row.input_id != expected_id or
                    row.combo != -1 or row.smooth or row.swap_ab or
                    (row.joy_left_axis, row.joy_right_axis,
                     row.joy_left_button, row.joy_right_button) != (10, 10, 17, 17)):
                r.fail(f"{name} has unsupported remap, modifier, or input source")
        axial_deadzone = rows[1].deadzone
        initial, repeat = timings
        if (not isfinite(axial_deadzone) or not 0.0 < axial_deadzone < 1.0 or
                not isfinite(initial) or initial < 0.0 or
                not isfinite(repeat) or repeat <= 0.0):
            r.fail(f"{name} has invalid scalar settings for scoped local-pad policy")
        result.append(MenuMoveRow(axial_deadzone, initial, repeat))
    return tuple(result)
