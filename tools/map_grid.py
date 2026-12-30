"""The small map's pixels: where on Earth each one is, in both projections. For the tools that make the maps."""
import numpy as np

MAP_WIDTH, MAP_HEIGHT = 166, 69
FLAT_NORTH, FLAT_SOUTH = 80.0, -60.0
SOUTH_HEIGHT = 13   # rows of the same size below that, for the huge flat map: down to 86.4 south
ROBINSON_NORTH, ROBINSON_SOUTH = 90.0, -90.0
ROBINSON_SHAPE = 1.9716   # its true width for a height of 1
# The left edge is at 169 degrees west, in the Bering Strait, moved to the nearest whole pixel.
CUT_COLUMNS = round((-169.0 + 180) / 360 * MAP_WIDTH)
CUT_LONGITUDE = -180 + CUT_COLUMNS * 360 / MAP_WIDTH

# Robinson's table, for each 5 degrees of latitude: how long the parallel is, and how far it is from the equator
_LATITUDES = np.arange(0, 95, 5.0)
_LENGTHS = np.array([1.0, 0.9986, 0.9954, 0.9900, 0.9822, 0.9730, 0.9600, 0.9427, 0.9216, 0.8962, 0.8679, 0.8350, 0.7986, 0.7597,
                     0.7186, 0.6732, 0.6213, 0.5722, 0.5322]) * min(1.0, MAP_HEIGHT * ROBINSON_SHAPE / MAP_WIDTH)
_DISTANCES = np.array([0.0, 0.0620, 0.1240, 0.1860, 0.2480, 0.3100, 0.3720, 0.4340, 0.4958, 0.5571, 0.6176, 0.6769, 0.7346, 0.7903,
                       0.8435, 0.8936, 0.9394, 0.9761, 1.0])


def wrap_longitude(degrees):   # to -180 up to 180
    return (degrees + 180) % 360 - 180


def robinson_y(latitude):
    return np.sign(latitude) * np.interp(abs(latitude), _LATITUDES, _DISTANCES)


_TOP, _BOTTOM = robinson_y(ROBINSON_NORTH), robinson_y(ROBINSON_SOUTH)


def robinson_row(latitude):   # as a decimal number of rows from the top
    return (_TOP - robinson_y(latitude)) / (_TOP - _BOTTOM) * MAP_HEIGHT


def robinson_rows(rows):
    """For rows (decimal, from the top): their latitudes, and their lengths as a share of the map's width."""
    y = _TOP - rows / MAP_HEIGHT * (_TOP - _BOTTOM)
    latitudes = np.sign(y) * np.interp(np.abs(y), _DISTANCES, _LATITUDES)
    return latitudes, np.interp(np.abs(latitudes), _LATITUDES, _LENGTHS)


class Grid:
    """The places of the map's pixels, or of samples x samples points in each.

    The projection is 'flat', 'robinson', or 'south' for the rows below the flat map.

    latitude, longitude and is_inside (False beside the Robinson globe) have a row for each row of points."""

    def __init__(self, projection, samples=1):
        self.projection, self.samples = projection, samples
        self.height = SOUTH_HEIGHT if projection == 'south' else MAP_HEIGHT
        width, height = MAP_WIDTH * samples, self.height * samples
        columns, rows = (np.arange(width) + 0.5) / samples, (np.arange(height) + 0.5) / samples
        if projection != 'robinson':
            rows += MAP_HEIGHT if projection == 'south' else 0
            latitudes = FLAT_NORTH - rows / MAP_HEIGHT * (FLAT_NORTH - FLAT_SOUTH)
            longitudes = wrap_longitude(CUT_LONGITUDE + columns / MAP_WIDTH * 360)
            self.row_lengths = np.ones(height)
            self.longitude = np.repeat(longitudes[None, :], height, 0)
            self.is_inside = np.ones((height, width), bool)
        else:
            latitudes, self.row_lengths = robinson_rows(rows)
            across = ((columns / MAP_WIDTH - 0.5) * 2)[None, :] / self.row_lengths[:, None]   # -1 to 1 on the globe
            self.longitude = wrap_longitude(CUT_LONGITUDE + (across + 1) * 180)
            self.is_inside = np.abs(across) <= 1
        self.latitude = np.repeat(latitudes[:, None], width, 1)

    def _by_pixel(self, values):
        return values.reshape(self.height, self.samples, MAP_WIDTH, self.samples)

    def mean(self, values):
        """The mean of each pixel's points."""
        return self._by_pixel(values).mean(axis=(1, 3))

    def count(self, values):
        return self._by_pixel(values).sum(axis=(1, 3))

    def known_mean(self, values):
        """The mean without the points outside the globe and the unknown (NaN) ones; NaN if that's all of them."""
        with np.errstate(all='ignore'):
            return np.nanmean(self._by_pixel(np.where(self.is_inside, values, np.nan)), axis=(1, 3))

    def era5_cells(self):
        """Indexes into an ERA5 field: 721 x 1440 points a quarter of a degree apart, from 90 north and from Greenwich."""
        return (np.clip(np.round((90 - self.latitude) / 0.25).astype(int), 0, 720),
                np.round((self.longitude % 360) / 0.25).astype(int) % 1440)

    def raster_cells(self, height, width):
        """Indexes into a picture of the whole world, from 90 north and 180 west."""
        return (np.clip(((90 - self.latitude) / 180 * height).astype(int), 0, height - 1),
                (((self.longitude + 180) % 360) / 360 * width).astype(int) % width)
