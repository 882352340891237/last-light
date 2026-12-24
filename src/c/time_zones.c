// Cities and time zones for the world time screen.
#include "time_zones.h"
#include "message_values.h"
#include "numbers.h"
#include "saved.h"

// Saved as they stand in memory: don't change the fields. The other cities are saved in parts of CITIES_PER_KEY,
// because one saved item holds 256 bytes.
static struct {
  uint8_t count;
  City cities[MAX_OWN_CITIES];
} s_own;
_Static_assert(sizeof s_own <= PERSIST_DATA_MAX_LENGTH, "Your cities must fit one saved item");
#define CITIES_PER_KEY 9

static City s_more[MAX_MORE_CITIES];
static int s_more_count;
static uint8_t s_more_shown[MAX_MORE_CITIES];  // index into s_more of those that aren't also one of your own
static int s_more_shown_count;

static City s_pattern_cities[TZ_PATTERN_COUNT];

static void leave_out_own_cities(void) {
  s_more_shown_count = 0;
  for (int i = 0; i < s_more_count; i++) {
    bool is_own = false;
    for (int j = 0; j < s_own.count; j++) is_own |= !strncmp(s_own.cities[j].code, s_more[i].code, 3);
    if (!is_own) s_more_shown[s_more_shown_count++] = i;
  }
}

void cities_load(void) {
  saved_read(SAVED_OWN_CITIES, &s_own, sizeof s_own);
  if (s_own.count > MAX_OWN_CITIES) s_own.count = 0;
  s_more_count = persist_exists(SAVED_MORE_CITIES_COUNT) ? persist_read_int(SAVED_MORE_CITIES_COUNT) : 0;
  if (s_more_count > MAX_MORE_CITIES) s_more_count = 0;
  for (int first = 0; first < s_more_count; first += CITIES_PER_KEY) {
    int count = MIN(s_more_count - first, CITIES_PER_KEY);
    if (!saved_read(SAVED_MORE_CITIES + first / CITIES_PER_KEY, &s_more[first], count * sizeof(City))) s_more_count = 0;
  }
  leave_out_own_cities();
}

static void read_city(City *city, const uint8_t *from) {
  _Static_assert(sizeof(City) == 28, "City must match the message");
  memcpy(city, from, sizeof *city);
  city->code[sizeof city->code - 1] = 0;
  city->name[sizeof city->name - 1] = 0;
  city->offset = in_range_or(city->offset, -720, 840, 0);
  city->later_offset = in_range_or(city->later_offset, -720, 840, city->offset);
  city->latitude_e2 = in_range_or(city->latitude_e2, -9000, 9000, 0);
  city->longitude_e2 = in_range_or(city->longitude_e2, -18000, 18000, 0);
  if (city->change_at < 0) city->change_at = 0;
}

// WORLD: your cities, one after another.
static void receive_own(const Tuple *tuple) {
  s_own.count = MIN(tuple->length / (int)sizeof(City), MAX_OWN_CITIES);
  for (int i = 0; i < s_own.count; i++) read_city(&s_own.cities[i], tuple->value->data + i * sizeof(City));
  persist_write_data(SAVED_OWN_CITIES, &s_own, sizeof s_own);
  leave_out_own_cities();
}

// CASIO: the number of the first city in this message, how many there are in all, then the cities. The list is too
// long for one message; it counts, and is saved, once the last part is in.
static void receive_more(const Tuple *tuple) {
  const uint8_t *bytes = tuple->value->data;
  int first = bytes[0], total = MIN(bytes[1], MAX_MORE_CITIES), count = (tuple->length - 2) / (int)sizeof(City);
  for (int i = 0; i < count && first + i < total; i++) read_city(&s_more[first + i], bytes + 2 + i * sizeof(City));
  if (first + count < total) return;
  s_more_count = total;
  persist_write_int(SAVED_MORE_CITIES_COUNT, total);
  for (int i = 0; i < total; i += CITIES_PER_KEY) {
    persist_write_data(
        SAVED_MORE_CITIES + i / CITIES_PER_KEY, &s_more[i], MIN(total - i, CITIES_PER_KEY) * sizeof(City));
  }
  leave_out_own_cities();
}

void cities_receive(DictionaryIterator *message) {
  const Tuple *tuple = message_bytes(message, MESSAGE_KEY_WORLD);
  if (tuple) receive_own(tuple);
  tuple = message_bytes(message, MESSAGE_KEY_CASIO);
  if (tuple && tuple->length >= 2) receive_more(tuple);
}

static int read_int16(const uint8_t *bytes) { return (int16_t)(bytes[0] | bytes[1] << 8); }

static int32_t read_int32(const uint8_t *bytes) { return (uint16_t)read_int16(bytes) | (uint32_t)read_int16(bytes + 2) << 16; }

// A pattern in the file: the offset before 2026, how many changes follow, then for each its time and new offset.
static void read_pattern_offsets(ResHandle file, int pattern, time_t now, City *city) {
  enum { MAX_CHANGES = 16, HEADER_BYTES = 3, CHANGE_BYTES = 6 };
  uint8_t bytes[MAX_CHANGES * CHANGE_BYTES];
  resource_load_byte_range(file, TZ_PATTERNS_AT + 2 * pattern, bytes, 2);
  int at = (uint16_t)read_int16(bytes);
  resource_load_byte_range(file, at, bytes, HEADER_BYTES);
  city->offset = city->later_offset = read_int16(bytes);
  int count = MIN(bytes[2], MAX_CHANGES);
  if (count) resource_load_byte_range(file, at + HEADER_BYTES, bytes, count * CHANGE_BYTES);
  for (int i = 0; i < count; i++) {
    const uint8_t *change = bytes + i * CHANGE_BYTES;
    city->later_offset = read_int16(change + 4);
    if (read_int32(change) > now) {
      city->change_at = read_int32(change);
      return;
    }
    city->offset = city->later_offset;
  }
}

static void name_pattern_city(City *city) {
  // cut short by the map's 11 letters, or better known by another name
  static const char *const BETTER_NAMES[][2] = {
      {"Tel Aviv-Ya", "Tel Aviv"},  {"Rangoon", "Yangon"},     {"Petropavlov", "Kamchatka"},
      {"Yuzhno Sakh", "Sakhalin"},  {"Ponta Delga", "Azores"}, {"Maitri Stat", "Maitri"},
      {"Waitangi", "Chatham Is"},   {"Alofi", "Niue"},
  };
  for (size_t i = 0; i < ARRAY_LENGTH(BETTER_NAMES); i++) {
    if (!strcmp(city->name, BETTER_NAMES[i][0])) {
      strncpy(city->name, BETTER_NAMES[i][1], sizeof city->name - 1);
      return;
    }
  }
  if (city->name[0]) return;
  int minutes = abs(city->offset);
  int length = snprintf(city->name, sizeof city->name, "UTC%c%d", city->offset < 0 ? '-' : '+', minutes / 60);
  if (minutes % 60) snprintf(city->name + length, sizeof city->name - length, ":%02d", minutes % 60);
}

void time_zone_patterns_refresh(void) {
  static time_t s_read_at;
  time_t now = time(NULL);
  if (s_read_at && now >= s_read_at && now - s_read_at < SECONDS_PER_MINUTE) return;
  s_read_at = now;
  ResHandle file = resource_get_handle(RESOURCE_ID_TZMAP);
  for (int i = 0; i < TZ_PATTERN_COUNT; i++) {
    City *city = &s_pattern_cities[i];
    uint8_t bytes[16];  // name (11), 0, latitude (int16), longitude (int16)
    resource_load_byte_range(file, TZ_CITIES_AT + sizeof bytes * i, bytes, sizeof bytes);
    *city = (City){.latitude_e2 = read_int16(bytes + 12), .longitude_e2 = read_int16(bytes + 14)};
    memcpy(city->name, bytes, 11);
    snprintf(city->code, sizeof city->code, "~%c%c", 'a' + i / 26, 'a' + i % 26);  // ~ never starts a real code
    read_pattern_offsets(file, i, now, city);
    name_pattern_city(city);
  }
}

int time_zone_pattern_offset(int pattern) { return s_pattern_cities[pattern].offset; }

int own_city_count(void) { return s_own.count; }

int city_count(void) { return s_own.count + s_more_shown_count + TZ_PATTERN_COUNT; }

const City *city_at(int index) {
  if (index < s_own.count) return &s_own.cities[index];
  index -= s_own.count;
  if (index < s_more_shown_count) return &s_more[s_more_shown[index]];
  time_zone_patterns_refresh();
  return &s_pattern_cities[index - s_more_shown_count];
}

int city_offset(const City *city, time_t now) {
  return city->change_at && now >= city->change_at ? city->later_offset : city->offset;
}

static bool is_pattern_city(const City *city) { return city->code[0] == '~'; }

bool city_is_open_ocean(const City *city) {
  return is_pattern_city(city) && !city->latitude_e2 && !city->longitude_e2;
}

// How well known a city is, 0 the best.
static int fame_rank(const City *city) {
  static const char CODES[] =
      "LONNYCPARTYOLAXHKGSYDDXBSINMOWBJSCHIDELBKKRIOCAIMEXROMBERMADSELLISATHHNLJRSYVRTPESTOKHITHRDENSCLWLGADLANCYHZKBL"
      "KTMDACRGNJEDGUMNOUYYTYEAFENRAIPPGAKLSAOISTJNBBNEPHXHFXFJITBUCHT";
  if (is_pattern_city(city)) return strncmp(city->name, "UTC", 3) ? 200 : 300;
  for (int i = 0; CODES[i]; i += 3) {
    if (!strncmp(CODES + i, city->code, 3)) return i / 3;
  }
  return 99;
}

int zones_in_use(int *cities) {
  time_t now = time(NULL);
  int offsets[MAX_CITIES], zones = 0;
  for (int i = 0; i < city_count(); i++) {
    const City *city = city_at(i);
    if (!strncmp(city->code, "UTC", 3)) continue;  // isn't a city: Select goes to it instead
    if (city_is_open_ocean(city)) continue;        // nobody lives there
    int offset = city_offset(city, now), zone = 0;
    while (zone < zones && offsets[zone] < offset) zone++;
    if (zone < zones && offsets[zone] == offset) {
      bool is_taken_by_own = cities[zone] < s_own.count;
      if (!is_taken_by_own && fame_rank(city) < fame_rank(city_at(cities[zone]))) cities[zone] = i;
      continue;
    }
    memmove(&offsets[zone + 1], &offsets[zone], (zones - zone) * sizeof offsets[0]);
    memmove(&cities[zone + 1], &cities[zone], (zones - zone) * sizeof cities[0]);
    offsets[zone] = offset;
    cities[zone] = i;
    zones++;
  }
  return zones;
}
