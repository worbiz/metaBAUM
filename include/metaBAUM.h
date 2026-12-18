#ifndef META_BAUM_H
#define META_BAUM_H

#define MAX_PATH_LEN 4096
#define MAX_META_KEYS 1024
#define VAULT_PASSWORD_LEN 128

#include <time.h>

typedef struct {
    char filepath[MAX_PATH_LEN];
    char format[32];          // z.B. "JPEG", "PNG"
    time_t last_modified;
    char **keys;
    char **values;
    int count;
} MetadataRecord;

// Vault-Kontext
typedef struct {
    char master_password[VAULT_PASSWORD_LEN];
    unsigned char enc_key[32];  // AES-256 Schlüssel (ableitet aus Passwort)
    int vault_initialized;
} VaultContext;

// Zentrale Funktions-Prototypen
int metaBAUM_init(VaultContext *vault);
void metaBAUM_cleanup(VaultContext *vault);
MetadataRecord metaBAUM_scan_file(const char *filepath);
int metaBAUM_remove_metadata(MetadataRecord *record, int field_index);
int metaBAUM_save_to_vault(VaultContext *vault, MetadataRecord *record);
int metaBAUM_load_from_vault(VaultContext *vault, MetadataRecord *record);

// Rückgabewerte für Library-Verfügbarkeit
#define META_LIB_EXIV2_AVAILABLE 0
#define META_LIB_OPENSSL_AVAILABLE 0

#endif // META_BAUM_H