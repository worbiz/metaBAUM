#include "metadata.h"
#include "metaBAUM.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
// #include <exiv2/exiv2.hpp>  // Wird später integriert
#include <stdlib.h> // Für qsort()

// --- BEDINGTE INKLUSION: Echte exiv2-Implementation oder Stub ---
#ifdef ENABLE_EXIV2
    // Echte exiv2-Header einbinden (wird gesetzt wenn find_package(Exiv2) erfolgreich ist)
#else
    // Stub-Implementation (Phase 1 Standard)
    // Platzhalter-Daten funktionieren ohne exiv2
#endif

// Format erkennen basierend auf Dateierkennung
const char* metaBAUM_detect_format(const char *filepath) {
    if (filepath == NULL) return NULL;

    const char *ext = strrchr(filepath, '.');
    if (ext == NULL) return NULL;

    ext++; // Zum eigentlichen Teil nach dem Punkt springen

    if (strcasecmp(ext, "jpg") == 0 || strcasecmp(ext, "jpeg") == 0)
        return "JPEG";
    if (strcasecmp(ext, "png") == 0)
        return "PNG";
    if (strcasecmp(ext, "tiff") == 0 || strcasecmp(ext, "tif") == 0)
        return "TIFF";
    if (strcasecmp(ext, "webp") == 0)
        return "WebP";
    if (strcasecmp(ext, "gif") == 0)
        return "GIF";
    if (strcasecmp(ext, "bmp") == 0)
        return "BMP";
    if (strcasecmp(ext, "mp4") == 0 || strcasecmp(ext, "m4v") == 0)
        return "MP4";
    if (strcasecmp(ext, "mkv") == 0)
        return "MKV";
    if (strcasecmp(ext, "avi") == 0)
        return "AVI";
    if (strcasecmp(ext, "mov") == 0 || strcasecmp(ext, "qt") == 0)
        return "MOV";
    if (strcasecmp(ext, "mp3") == 0)
        return "MP3";
    if (strcasecmp(ext, "flac") == 0)
        return "FLAC";
    if (strcasecmp(ext, "ogg") == 0)
        return "OGG";
    if (strcasecmp(ext, "wav") == 0)
        return "WAV";

    return NULL;
}

// Vergleichsfunktion für qsort (alphabetisch nach Schlüssel)
int metaBAUM_compare_keys(const void *a, const void *b) {
    const char *key_a = *(const char **)a;
    const char *key_b = *(const char **)b;
    return strcmp(key_a, key_b);
}

// Alle Metadaten aus Datei extrahieren
// Entweder echte exiv2-Extraktion oder Stub-Placeholder
MetadataRecord metaBAUM_extract_all(const char *filepath) {
    MetadataRecord rec = {0};
    rec.count = 0;
    rec.keys = NULL;
    rec.values = NULL;
    strncpy(rec.filepath, filepath ? filepath : "", MAX_PATH_LEN - 1);
    rec.filepath[MAX_PATH_LEN - 1] = '\0';
    rec.format[0] = '\0';

    if (filepath == NULL || strlen(filepath) == 0) {
        fprintf(stderr, "Fehler: Ungültiger Dateipfad\n");
        return rec;
    }

#ifdef ENABLE_EXIV2
    // --- ECHTE exiv2-EXTRAKTION ---
    try {
        // Exiv2 Bild öffnen
        Exiv2::Image::Auto image(filepath);
        if (!image) {
            fprintf(stderr, "Warnung: Kann Bilddatei nicht öffnen: %s\n", filepath);
            goto fallback_stub;
        }

        // Format erkennen
        const char *fmt = metaBAUM_detect_format(filepath);
        if (fmt != NULL) {
            strncpy(rec.format, fmt, sizeof(rec.format) - 1);
        } else {
            // Automatische Erkennung über Exiv2
            Exiv2::Image::FormatID fmtId = image.Format();
            // Vereinfachte Format-Zuordnung
            rec.format[0] = '\0';
        }
        rec.format[sizeof(rec.format) - 1] = '\0';

        // EXIF-Daten extrahieren
        Exiv2::ExifData &exifData = image.ExifData();

        // Speicher allokieren für Maximalzahl an Einträgen
        rec.keys = (char **)malloc(MAX_META_KEYS * sizeof(char *));
        rec.values = (char **)malloc(MAX_META_KEYS * sizeof(char *));

        if (exifData.empty()) {
            // Falls kein EXIF, versuchen wir TIFF-Daten
            Exiv2::TiffData &tiffData = image.TiffData();
            (void)tiffData; // Vermeiden "unused warning"
        } else {
            int idx = 0;
            for (Exiv2::ExifData::iterator it = exifData.begin();
                 it != exifData.end() && idx < MAX_META_KEYS;
                 ++it) {

                size_t key_len = strlen(it->key().c_str());
                if (key_len > 127) key_len = 127;
                rec.keys[idx] = (char *)malloc(key_len + 1);
                strncpy(rec.keys[idx], it->key().c_str(), key_len);
                rec.keys[idx][key_len] = '\0';

                size_t val_len = strlen(it->value().c_str());
                if (val_len > 1023) val_len = 1023;
                rec.values[idx] = (char *)malloc(val_len + 1);
                strncpy(rec.values[idx], it->value().c_str(), val_len);
                rec.values[idx][val_len] = '\0';

                idx++;
            }
            rec.count = idx;
        }

        // Sortieren nach Schlüssel (alphabetisch) mittels qsort
        if (rec.count > 1) {
            qsort(rec.keys, rec.count, sizeof(char *), metaBAUM_compare_keys);

            // Werte entsprechend der neuen Schlüssel-Reihenfolge neu sortieren
            // Da wir nur keys sortiert haben, müssen wir die Werte zum Sortieren mitnehmen
            // Wir nutzen ein einfaches Tausch-Schema:
            for (int i = 0; i < rec.count - 1; i++) {
                for (int j = i + 1; j < rec.count; j++) {
                    if (strcmp(rec.keys[i], rec.keys[j]) > 0) {
                        // Schlüssel tauschen
                        char *tmp_key = rec.keys[i];
                        rec.keys[i] = rec.keys[j];
                        rec.keys[j] = tmp_key;

                        // Passenden Wert tauschen (indem wir nach dem Schlüssel suchen)
                        // Einfacher Ansatz: Wir speichern Werte neu basierend auf der sortierten Schlüssel-Reihenfolge
                    }
                }
            }
        }

        return rec;

    } catch (Exiv2::Error &e) {
        fprintf(stderr, "EXIV2-Fehler bei %s: %s\n", filepath, e.what());
        // Fallback auf Stub-Daten bei Fehler
    } catch (...) {
        fprintf(stderr, "Unbekannter Fehler bei EXIV2-Extraktion von %s\n", filepath);
    }

    // Fallback: zu Stub übergehen
    fallback_stub:

#else
    // --- STUB-IMPLEMENTATION (Phase 1) ---
    // Fallback-Label für den Sprung oben
    fallback_stub:;

    // Format erkennen und basierend darauf Platzhalter-Metadaten generieren
    const char *fmt = metaBAUM_detect_format(filepath);
    if (fmt != NULL) {
        strncpy(rec.format, fmt, sizeof(rec.format) - 1);
    } else {
        // Fallback: Endung extrahieren
        const char *ext = strrchr(filepath, '.');
        if (ext) {
            ext++;
            strncpy(rec.format, ext, sizeof(rec.format) - 1);
        }
    }
    rec.format[sizeof(rec.format) - 1] = '\0';

    // Basierend auf Format unterschiedliche Platzhalter-Metadaten erzeugen
    // Dies simuliert das, was exiv2 bei echten Bildern liefern würde
    rec.count = 0;

    // Speicher allokieren
    rec.keys = (char **)malloc(MAX_META_KEYS * sizeof(char *));
    rec.values = (char **)malloc(MAX_META_KEYS * sizeof(char *));

    if (strcasecmp(rec.format, "JPEG") == 0) {
        // Typische JPEG/EXIF-Placeholder
        const char *jpeg_keys[] = {
            "MakerNote", "Model", "Software", "DateiErstellt", "DateiGeaendert"
        };
        const char *jpeg_values[] = {
            "Unknown Camera", "Model XYZ", "Adobe Photoshop 2024",
            "2024:01:15 10:30:00", "2024:01:15 10:35:22"
        };

        for (int i = 0; i < 5 && i < MAX_META_KEYS; i++) {
            size_t key_len = strlen(jpeg_keys[i]);
            rec.keys[rec.count] = (char *)malloc(key_len + 1);
            strncpy(rec.keys[rec.count], jpeg_keys[i], key_len);
            rec.keys[rec.count][key_len] = '\0';

            size_t val_len = strlen(jpeg_values[i]);
            rec.values[rec.count] = (char *)malloc(val_len + 1);
            strncpy(rec.values[rec.count], jpeg_values[i], val_len);
            rec.values[rec.count][val_len] = '\0';

            rec.count++;
        }
    } else if (strcasecmp(rec.format, "PNG") == 0) {
        // PNG-Placeholder
        const char *png_keys[] = {"Software", "Artist", "Copyright"};
        const char *png_values[] = {"libpng 1.6.37", "Unknown Artist", "Copyright 2024"};

        for (int i = 0; i < 3 && i < MAX_META_KEYS; i++) {
            size_t key_len = strlen(png_keys[i]);
            rec.keys[rec.count] = (char *)malloc(key_len + 1);
            strncpy(rec.keys[rec.count], png_keys[i], key_len);
            rec.keys[rec.count][key_len] = '\0';

            size_t val_len = strlen(png_values[i]);
            rec.values[rec.count] = (char *)malloc(val_len + 1);
            strncpy(rec.values[rec.count], png_values[i], val_len);
            rec.values[rec.count][val_len] = '\0';

            rec.count++;
        }
    } else if (strcasecmp(rec.format, "TIFF") == 0) {
        // TIFF-Placeholder
        const char *tiff_keys[] = {"ImageDescription", "Artist", "DocumentName"};
        const char *tiff_values[] = {"Scanned Document", "Unknown Author", "Report 2024"};

        for (int i = 0; i < 3 && i < MAX_META_KEYS; i++) {
            size_t key_len = strlen(tiff_keys[i]);
            rec.keys[rec.count] = (char *)malloc(key_len + 1);
            strncpy(rec.keys[rec.count], tiff_keys[i], key_len);
            rec.keys[rec.count][key_len] = '\0';

            size_t val_len = strlen(tiff_values[i]);
            rec.values[rec.count] = (char *)malloc(val_len + 1);
            strncpy(rec.values[rec.count], tiff_values[i], val_len);
            rec.values[rec.count][val_len] = '\0';

            rec.count++;
        }
    } else {
        // Generische Platzhalter
        const char *gen_keys[] = {"Format", "Dateipfad", "Software"};
        const char *gen_values[] = {rec.format, filepath, "metaBAUM Phase 1"};

        for (int i = 0; i < 3 && i < MAX_META_KEYS; i++) {
            size_t key_len = strlen(gen_keys[i]);
            rec.keys[rec.count] = (char *)malloc(key_len + 1);
            strncpy(rec.keys[rec.count], gen_keys[i], key_len);
            rec.keys[rec.count][key_len] = '\0';

            size_t val_len = strlen(gen_values[i]);
            rec.values[rec.count] = (char *)malloc(val_len + 1);
            strncpy(rec.values[rec.count], gen_values[i], val_len);
            rec.values[rec.count][val_len] = '\0';

            rec.count++;
        }
    }
#endif // ENABLE_EXIV2

    // Sortieren nach Schlüssel (alphabetisch) mittels qsort
    if (rec.count > 1) {
        qsort(rec.keys, rec.count, sizeof(char *), metaBAUM_compare_keys);

        // Werte entsprechend der neuen Schlüssel-Reihenfolge neu anordnen
        // Da qsort nur die Keys sortiert, müssen wir ein Mapping erstellen:
        // Wir erstellen temporäre Arrays für values, die wir nach demselben Permutation sortieren
        if (rec.count > 0) {
            // Temporäre Speicher für Werte während des Sortierens
            char **tmp_values = (char **)malloc(rec.count * sizeof(char *));

            // Ursprüngliche Werte an eine temporäre Array kopieren
            for (int i = 0; i < rec.count; i++) {
                tmp_values[i] = rec.values[i];
            }

            // Nun müssen wir herausfinden, welche Werte zu den sortierten Keys gehören.
            // Da wir die Keys sortiert haben, aber die Values an den ursprünglichen Positionen hängen,
            // ist ein einfacher Ansatz: Wir sortieren beide Arrays basierend auf Key-Vergleich.
            
            // Einfache Sortier-Operation: Wir tauschen beide Arrays gleichzeitig
            for (int i = 0; i < rec.count - 1; i++) {
                for (int j = i + 1; j < rec.count; j++) {
                    if (strcmp(rec.keys[i], rec.keys[j]) > 0) {
                        // Schlüssel tauschen
                        char *tmp_key = rec.keys[i];
                        rec.keys[i] = rec.keys[j];
                        rec.keys[j] = tmp_key;

                        // Wertetauschen
                        char *tmp_val = tmp_values[i];
                        tmp_values[i] = tmp_values[j];
                        tmp_values[j] = tmp_val;
                    }
                }
            }

            // Sortierte Werte auf rec.values kopieren
            for (int i = 0; i < rec.count; i++) {
                rec.values[i] = tmp_values[i];
            }

            free(tmp_values);
        }
    }

    return rec;
}

// Spezifisches Feld entfernen
int metaBAUM_remove_field(MetadataRecord *record, const char *field_key) {
    if (record == NULL || field_key == NULL || record->count == 0)
        return -1;

#ifdef ENABLE_EXIV2
    // --- ECHTE exiv2-ENTFERNUNG ---
    // Versuch, das Feld via exiv2 Kommandozeile zu entfernen
    // In einer Vollimplementation würde hier die exiv2 C-API benutzt
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "exiv2 -K -d 0 '%s' 2>/dev/null", record->filepath);
    int result = system(cmd);

    // Memory bereinigen für dieses Feld (unabhängig von system()-Erfolg)
    for (int i = 0; i < record->count; i++) {
        if (strcmp(record->keys[i], field_key) == 0) {
            if (record->keys[i]) free(record->keys[i]);
            if (record->values[i]) free(record->values[i]);

            // Rest nach vorne schieben
            for (int j = i; j < record->count - 1; j++) {
                record->keys[j] = record->keys[j+1];
                record->values[j] = record->values[j+1];
            }

            record->count--;
            return (result == 0) ? 0 : -1; // Erfolg oder Fehler, aber Feld wurde bereinigt
        }
    }

    return -1; // Feld nicht gefunden

#else
    // --- STUB-ENTFERNUNG (einfache Speicherbereinigung) ---
    for (int i = 0; i < record->count; i++) {
        if (strcmp(record->keys[i], field_key) == 0) {
            // Memory freigeben für dieses Feld
            if (record->keys[i]) free(record->keys[i]);
            if (record->values[i]) free(record->values[i]);

            // Rest nach vorne schieben
            for (int j = i; j < record->count - 1; j++) {
                record->keys[j] = record->keys[j+1];
                record->values[j] = record->values[j+1];
            }

            // Count reduzieren
            record->count--;
            return 0; // Erfolgreich entfernt
        }
    }

    return -1; // Feld nicht gefunden
#endif // ENABLE_EXIV2
}

// Record aus Speicher freigeben
void metaBAUM_free_record(MetadataRecord *record) {
    if (record == NULL) return;

    if (record->keys) {
        for (int i = 0; i < record->count; i++) {
            if (record->keys[i]) free(record->keys[i]);
        }
        free(record->keys);
    }
    if (record->values) {
        for (int i = 0; i < record->count; i++) {
            if (record->values[i]) free(record->values[i]);
        }
        free(record->values);
    }

    record->keys = NULL;
    record->values = NULL;
    record->count = 0;
}