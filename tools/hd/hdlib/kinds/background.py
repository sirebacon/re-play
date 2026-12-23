"""Room pictures, one a camera. Key: room/<room>/camera-<nn>."""
from ..picture import PictureKind


class Background(PictureKind):
    name = "background"


KIND = Background()
