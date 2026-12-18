#ifndef META_VAULT_H
#define META_VAULT_H

#include "metaBAUM.h"

// Vault initialisieren (Passwort abfragen oder erstellen)
int metaBAUM_vault_init(VaultContext *vault, const char *vault_path);

// Vault schließen und speichern
void metaBAUM_vault_save(VaultContext *vault);

// Passwort prüfen (1 = ok, 0 = falsch)
int metaBAUM_vault_check_password(VaultContext *vault, const char *passphrase);

// Metadatensatz in Vault speichern (verschlüsselt)
int metaBAUM_vault_store_record(VaultContext *vault, MetadataRecord *record);

// Metadatensatz aus Vault laden (dechifftert)
int metaBAUM_vault_retrieve_record(VaultContext *vault, MetadataRecord *record);

// Vault löschen (secure)
void metaBAUM_vault_destroy(VaultContext *vault);

#endif // META_VAULT_H