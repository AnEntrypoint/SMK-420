import demos
import own
import parts


def takes():
    yield from own.takes()
    yield from demos.takes()
    yield from parts.takes()
