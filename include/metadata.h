#ifndef META_METADATA_H
#define META_METADATA_H

#include "metaBAUM.h"

// Format erkennen basierend auf Datei-Erweiterung
const char* metaBAUM_detect_format(const char *filepath);

// Alle Metadaten aus Datei extrahieren
MetadataRecord metaBAUM_extract_all(const char *filepath);

// Spezifisches Feld entfernen (Index basierend auf keys[])
// Gibt -1 zurück wenn nicht gefunden
int metaBAUM_remove_field(MetadataRecord *record, const char *field_key);

// Aufräumen - Memory freigeben
void metaBAUM_free_record(MetadataRecord *record);

#endif // META_METADATA_H