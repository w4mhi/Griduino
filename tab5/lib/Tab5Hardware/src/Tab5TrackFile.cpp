/*
  File:     Tab5TrackFile.cpp

  Purpose:  Writes the track as KML files. See Tab5TrackFile.h

  Safety:   The new contents go to a temporary file first, which then replaces the old file.
            If power is lost in between, either the old or the new file is still complete.

  Adding:   Each file ends with a comment that holds the last saved point. A file without it
            was made or edited by someone else, so we use the next name: 2026-12-29-2.kml
*/
#include "Tab5TrackFile.h"
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static const char *END_FORMAT = "<!-- Griduino end %lu %.5f %.5f -->\n";   // last time, lat, long
static const char *END_START  = "<!-- Griduino end ";
static const char *END_KML    = "</Document>\n</kml>\n";

static const char *KML_START = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                               "<kml xmlns=\"http://www.opengis.net/kml/2.2\">\n"
                               "<Document>\n"
                               "<name>Griduino %s</name>\n"
                               "<Style id=\"path\"><LineStyle><color>ffe6d728</color><width>4</width></LineStyle></Style>\n"
                               "<Style id=\"point\">"
                               "<IconStyle><scale>0.5</scale><Icon><href>http://maps.google.com/mapfiles/kml/shapes/shaded_dot.png</href></Icon></IconStyle>"
                               "<LabelStyle><scale>0</scale></LabelStyle></Style>\n";

struct FileEnd {
  long offset;   // where new points can be written
  unsigned long time;
  double lat, lng;
};

enum FileKind { FILE_MISSING,
                FILE_OURS,
                FILE_OTHER };

static FileKind examine(const char *path, FileEnd *end) {
  FILE *file = fopen(path, "rb");
  if (!file) {
    struct stat info;
    return (stat(path, &info) == 0) ? FILE_OTHER : FILE_MISSING;
  }
  char tail[201];
  fseek(file, 0, SEEK_END);
  long size  = ftell(file);
  long start = max(0L, size - 200L);
  fseek(file, start, SEEK_SET);
  size_t length = fread(tail, 1, 200, file);
  fclose(file);
  tail[length] = 0;

  const char *mark = strstr(tail, END_START);
  if (!mark || sscanf(mark + strlen(END_START), "%lu %lf %lf", &end->time, &end->lat, &end->lng) != 3 || !strstr(mark, END_KML)) {
    return FILE_OTHER;
  }
  end->offset = start + (mark - tail);
  return FILE_OURS;
}

static bool copyStart(FILE *target, const char *path, long length) {
  FILE *source = fopen(path, "rb");
  if (!source) {
    return false;
  }
  static char buffer[4096];
  while (length > 0) {
    size_t n = fread(buffer, 1, min(length, (long)sizeof(buffer)), source);
    if (n == 0 || fwrite(buffer, 1, n, target) != n) {
      break;
    }
    length -= n;
  }
  fclose(source);
  return (length == 0);
}

static void timeText(char *result, size_t size, const char *format, time_t t) {
  struct tm parts;
  gmtime_r(&t, &parts);
  strftime(result, size, format, &parts);
}

// one folder for each save, with the driven lines and the points
static void writePoints(FILE *file, const TrackPoint *points, int count, const FileEnd *previous, int zone) {
  char from[8], to[8];
  timeText(from, sizeof(from), "%H:%M", points[0].time + zone);
  timeText(to, sizeof(to), "%H:%M", points[count - 1].time + zone);
  fprintf(file, "<Folder><name>%s - %s</name>\n", from, to);

  for (int first = 0; first < count;) {
    int last = first;
    while (last + 1 < count && !points[last + 1].newLine) {
      last++;
    }
    bool connect = (first == 0 && previous && !points[0].newLine);
    if (connect || last > first) {
      fprintf(file, "<Placemark><name>Path</name><styleUrl>#path</styleUrl><LineString><tessellate>1</tessellate><coordinates>\n");
      if (connect) {
        fprintf(file, "%.5f,%.5f\n", previous->lng, previous->lat);
      }
      for (int ii = first; ii <= last; ii++) {
        fprintf(file, "%.5f,%.5f\n", points[ii].lng, points[ii].lat);
      }
      fprintf(file, "</coordinates></LineString></Placemark>\n");
    }
    first = last + 1;
  }

  for (int ii = 0; ii < count; ii++) {
    const TrackPoint &p = points[ii];
    char when[24], local[20];
    timeText(when, sizeof(when), "%Y-%m-%dT%H:%M:%SZ", p.time);
    timeText(local, sizeof(local), "%H:%M:%S", p.time + zone);
    fprintf(file,
            "<Placemark><name>%s</name><description>%s local time, %.0f mph, %.0f degrees, altitude %.0f m, %d satellites</description>"
            "<TimeStamp><when>%s</when></TimeStamp><styleUrl>#point</styleUrl><Point><coordinates>%.5f,%.5f</coordinates></Point></Placemark>\n",
            p.grid6, local, p.speed, p.direction, p.altitude, p.satellites, when, p.lng, p.lat);
  }
  fprintf(file, "</Folder>\n");
}

// all points are from the same day
static bool saveDay(const char *folder, const TrackPoint *points, int count, int zone, TrackStatus *status) {
  char day[12], name[32], path[64], temp[72];
  timeText(day, sizeof(day), "%Y-%m-%d", points[0].time + zone);

  FileEnd end   = {};
  FileKind kind = FILE_OTHER;
  for (int number = 1; kind == FILE_OTHER; number++) {
    if (number > 99) {
      return false;
    }
    if (number == 1) {
      snprintf(name, sizeof(name), "%s.kml", day);
    } else {
      snprintf(name, sizeof(name), "%s-%d.kml", day, number);
    }
    snprintf(path, sizeof(path), "%s/%s", folder, name);
    snprintf(temp, sizeof(temp), "%s.tmp", path);
    kind = examine(path, &end);
    FileEnd tempEnd;
    if (kind == FILE_MISSING && examine(temp, &tempEnd) == FILE_OURS && rename(temp, path) == 0) {
      kind = examine(path, &end);   // power was lost just before the last step
    }
  }

  while (count > 0 && kind == FILE_OURS && points[0].time <= end.time) {
    points++;   // already in the file
    count--;
  }
  strlcpy(status->filename, name, sizeof(status->filename));
  if (count == 0) {
    return true;
  }

  FILE *file = fopen(temp, "wb");
  if (!file) {
    return false;
  }
  bool ok = true;
  if (kind == FILE_OURS) {
    ok = copyStart(file, path, end.offset);
  } else {
    fprintf(file, KML_START, day);
  }
  if (ok) {
    writePoints(file, points, count, (kind == FILE_OURS) ? &end : nullptr, zone);
    const TrackPoint &p = points[count - 1];
    fprintf(file, END_FORMAT, (unsigned long)p.time, p.lat, p.lng);
    fputs(END_KML, file);
  }
  ok = ok && !ferror(file);
  ok = (fflush(file) == 0) && ok;
  ok = (fsync(fileno(file)) == 0) && ok;
  ok = (fclose(file) == 0) && ok;

  // read it back before the old file is replaced
  FileEnd check;
  ok = ok && examine(temp, &check) == FILE_OURS && check.time == points[count - 1].time;
  if (!ok) {
    unlink(temp);
    return false;
  }
  if (kind == FILE_OURS && unlink(path) != 0) {
    return false;
  }
  if (rename(temp, path) != 0) {
    return false;
  }
  status->added += count;
  return true;
}

TrackResult tab5WriteTrackFiles(const char *root, const TrackPoint *points, int count, int timeZone, TrackStatus *status) {
  const int zone = timeZone * 3600;
  char folder[32];
  snprintf(folder, sizeof(folder), "%s/Griduino", root);
  struct stat info;
  if (stat(folder, &info) != 0 && mkdir(folder, 0777) != 0) {
    return TRACK_WRITE_ERROR;
  }

  for (int first = 0; first < count;) {
    const uint32_t day = (points[first].time + zone) / 86400;
    int next           = first + 1;
    while (next < count && (points[next].time + zone) / 86400 == day) {
      next++;
    }
    if (!saveDay(folder, &points[first], next - first, zone, status)) {
      return TRACK_WRITE_ERROR;
    }
    first = next;
  }
  return TRACK_SAVED;
}
