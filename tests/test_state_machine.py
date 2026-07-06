"""Host side simulator for the sujood counter state machine.

Mirrors the C state machine in sujood_counter.ino exactly so the debounce,
sustain, and reset logic can be checked without hardware. Drives the
state machine with synthetic mV traces and asserts the contact count.

Run: python test_state_machine.py
"""

PRESS_DELTA       = 300
RELEASE_DELTA     = 150
CONFIRM_PRESS_N   = 4
CONFIRM_RELEASE_N = 4
SUSTAIN_MS        = 250
MAX_PRESS_MS      = 3000
LOOP_DELAY_MS     = 20

IDLE, PRESSING, CONFIRMED = 0, 1, 2


class SujoodMachine:
    def __init__(self, baseline1=2000, baseline2=2000):
        self.baseline1 = baseline1
        self.baseline2 = baseline2
        self.state = IDLE
        self.press_streak = 0
        self.release_streak = 0
        self.press_start_ms = 0
        self.contact = 0
        self.led = 0
        self.now_ms = 0

    def step(self, mv1, mv2):
        ad1 = abs(mv1 - self.baseline1)
        ad2 = abs(mv2 - self.baseline2)
        press_hit   = ad1 >= PRESS_DELTA   and ad2 >= PRESS_DELTA
        release_hit = ad1 <= RELEASE_DELTA and ad2 <= RELEASE_DELTA

        if press_hit:
            self.press_streak += 1
            self.release_streak = 0
        elif release_hit:
            self.release_streak += 1
            self.press_streak = 0

        if self.state == IDLE:
            if self.press_streak >= CONFIRM_PRESS_N:
                self.state = PRESSING
                self.press_start_ms = self.now_ms
        elif self.state == PRESSING:
            if self.release_streak >= CONFIRM_RELEASE_N:
                self.state = IDLE
            elif self.now_ms - self.press_start_ms > MAX_PRESS_MS:
                self.state = IDLE
            elif self.now_ms - self.press_start_ms >= SUSTAIN_MS and press_hit:
                self.contact += 1
                if self.contact % 2 == 0:
                    self.led += 1
                    if self.led >= 4:
                        self.led = 0
                        self.contact = 0
                self.state = CONFIRMED
        elif self.state == CONFIRMED:
            if self.release_streak >= CONFIRM_RELEASE_N:
                self.state = IDLE

        self.now_ms += LOOP_DELAY_MS


def drive(machine, trace):
    for mv1, mv2, n in trace:
        for _ in range(n):
            machine.step(mv1, mv2)


def test_single_valid_sujood_counts_one():
    m = SujoodMachine()
    drive(m, [
        (2000, 2000, 10),
        (2500, 2500, 25),
        (2000, 2000, 10),
    ])
    assert m.contact == 1, f"expected 1 contact, got {m.contact}"


def test_two_contacts_lights_one_led():
    m = SujoodMachine()
    for _ in range(2):
        drive(m, [
            (2500, 2500, 25),
            (2000, 2000, 10),
        ])
    assert m.contact == 2, f"expected 2 contacts, got {m.contact}"
    assert m.led == 1, f"expected 1 LED, got {m.led}"


def test_eight_contacts_resets_cycle():
    m = SujoodMachine()
    for _ in range(8):
        drive(m, [
            (2500, 2500, 25),
            (2000, 2000, 10),
        ])
    assert m.contact == 0, f"expected reset to 0 contacts, got {m.contact}"
    assert m.led == 0, f"expected reset to 0 LEDs, got {m.led}"


def test_brief_press_does_not_count():
    m = SujoodMachine()
    drive(m, [
        (2000, 2000, 10),
        (2500, 2500, 6),
        (2000, 2000, 10),
    ])
    assert m.contact == 0, f"expected 0 contacts, got {m.contact}"


def test_polarity_agnostic_negative_delta_counts():
    m = SujoodMachine()
    drive(m, [
        (2000, 2000, 10),
        (1500, 1500, 25),
        (2000, 2000, 10),
    ])
    assert m.contact == 1, f"expected 1 contact on negative delta, got {m.contact}"


def test_single_sensor_press_does_not_count():
    m = SujoodMachine()
    drive(m, [
        (2500, 2000, 25),
        (2000, 2000, 10),
    ])
    assert m.contact == 0, f"expected 0 contacts when only one sensor trips, got {m.contact}"


if __name__ == "__main__":
    for name in list(globals()):
        if name.startswith("test_"):
            fn = globals()[name]
            if callable(fn):
                fn()
                print(f"ok  {name}")
    print("\nall tests passed")
