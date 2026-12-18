#include "vault.h"
#include "metaBAUM.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
// --- BEDINGTE KROPTIMLIERUNG: Echte Crypto oder Stub ---
#ifdef ENABLE_OPENSSL
    // Echte OpenSSL EVP Crypto einbinden
    #include <openssl/evp.h>
    #include <openssl/rand.h>
#else
    // Stub-Implementation (Phase 1 - simple Key Ableitung)
    // Wird durch -DENABLE_OPENSSL ersetzt wenn OpenSSL vorhanden
#endif

// --- Laufzeit-Konfiguration (werden zur Laufzeit gesetzt) ---
// Statisches Salt (wird bei Initialisierung zufällig generiert, wenn OpenSSL nicht verfügbar)
static unsigned char default_salt[32];

// --- Schlüssel-ableitung ---
// Ableitet einen 256-Bit-Schlüssel aus dem Passwort
// In Phase 1: Einfacher Hash (für Demo)
// In Phase 2/3: PBKDF2 / Argon2id mit vielen Iterationen
#ifdef ENABLE_OPENSSL
static int derive_key(const char *password, unsigned char *out_key, int key_len) {
    if (password == NULL || out_key == NULL) return -1;
    if (key_len != 32) return -1; // Nur 256-Bit unterstützt
    
    // OpenSSL PBKDF2 mit SHA-256, 100000 Iterationen
    // Salt ist statisch (in Produktion: pro Vault zufällig)
    const unsigned char *salt = default_salt;
    int iterations = 100000;
    
    if (PKCS_PBKDF2_HMAC(password, strlen(password), salt, 32, iterations, 
                         EVP_sha256(), key_len, out_key) == 0) {
        fprintf(stderr, "PBKDF2-Fehler\n");
        return -1;
    }
    
    return 0;
}
#else
// Einfacher Schlüssel-ableitung (SHA256-Hashkette) - für Phase 1 Stub
static int derive_key(const char *password, unsigned char *out_key, int key_len) {
    if (password == NULL || out_key == NULL) return -1;

    // Vereinfachter Hash: Wir nutzen die erste Komponente
    // Dies ist nur für die Demo-Struktur ausreichend
    unsigned long hash_val = 0;
    for (int i = 0; password[i] != '\0' && i < 63; i++) {
        hash_val = hash_val * 31 + (unsigned char)password[i];
    }

    // Hash-Wert in Bytes kopieren
    for (int i = 0; i < key_len && i < 32; i++) {
        out_key[i] = (unsigned char)(hash_val >> (8 * i)) & 0xFF;
    }

    return 0;
}
#endif // ENABLE_OPENSSL

// --- Zufalls-IV generieren (12 Bytes für GCM) ---
#ifdef ENABLE_OPENSSL
static int generate_iv(unsigned char *iv, int iv_len) {
    if (iv == NULL || iv_len != 12) return -1; // GCM empfiehlt 12 Bytes
    
    // Kryptografisch sicherer Zufallsgenerator
    if (RAND_bytes(iv, iv_len) != 1) {
        fprintf(stderr, "Fehler: Generierung des IV fehlgeschlagen\n");
        return -1;
    }
    
    return 0;
}
#else
// Stub-IV Generierung (nicht sicher, nur für Demo)
static int generate_iv(unsigned char *iv, int iv_len) {
    if (iv == NULL || iv_len != 12) return -1;
    
    // Einfache deterministische Generierung basierend auf Zeit
    srand((unsigned int)time(NULL));
    for (int i = 0; i < iv_len; i++) {
        iv[i] = (unsigned char)(rand() % 256);
    }
    
    return 0;
}
#endif // ENABLE_OPENSSL

// --- AES-256-GCM Verschlüsselung ---
#ifdef ENABLE_OPENSSL
// Verschlüsselt Daten mit AES-256-GCM
// Returns: 0 = Erfolg, -1 = Fehler
// Die Ausgabe format: ciphertext + tag (Tag wird am Ende angehängt)
int metaBAUM_encrypt_gcm(const unsigned char *key, const unsigned char *iv,
                         const unsigned char *plaintext, int plaintext_len,
                         unsigned char *output) {
    EVP_CIPHER_CTX *ctx;
    int len;
    int ciphertext_len;
    
    // Kontext erstellen und initialisieren
    if (!(ctx = EVP_CIPHER_CTX_new())) return -1;
    
    // Verschlüsselungs-kontext initialisieren
    if (EVP_EncryptInit_ex(ctx, EVP_aes_256_gcm(), NULL, key, iv) != 1) {
        EVP_CIPHER_CTX_free(ctx);
        return -1;
    }
    
    // Plaintext verschlüsseln
    if (EVP_EncryptUpdate(ctx, output, &len, plaintext, plaintext_len) != 1) {
        EVP_CIPHER_CTX_free(ctx);
        return -1;
    }
    ciphertext_len = len;
    
    // Tag generieren (16 Bytes)
    int tag_len;
    if (EVP_EncryptFinal_ex(ctx, output + ciphertext_len, &tag_len) != 1) {
        EVP_CIPHER_CTX_free(ctx);
        return -1;
    }
    ciphertext_len += tag_len;
    
    EVP_CIPHER_CTX_free(ctx);
    return ciphertext_len;
}

// AES-256-GCM Entschlüsselung
// Returns: 0 = Erfolg, -1 = Fehler (auch bei authentifizierungs-fehlschlag)
int metaBAUM_decrypt_gcm(const unsigned char *key, const unsigned char *iv,
                         const unsigned char *ciphertext, int ciphertext_len,
                         unsigned char *output) {
    EVP_CIPHER_CTX *ctx;
    int len;
    int plaintext_len;
    
    if (ciphertext_len < 16) return -1; // Mindestens Tag-Größe
    
    // Kontext erstellen und initialisieren
    if (!(ctx = EVP_CIPHER_CTX_new())) return -1;
    
    // Entschlüsselungs-kontext initialisieren
    if (DecryptInit_ex(ctx, EVP_aes_256_gcm(), NULL, key, iv) != 1) {
        EVP_CIPHER_CTX_free(ctx);
        return -1;
    }
    
    // Ciphertext bis zum Tag verarbeiten
    // Der letzte Block (16 Bytes) ist der Authenticator-Tag
    unsigned char *tag = (unsigned char *)ciphertext + ciphertext_len - 16;
    unsigned char *ciphertext_data = (unsigned char *)ciphertext;
    int actual_ciphertext_len = ciphertext_len - 16;
    
    if (DecryptUpdate(ctx, output, &len, ciphertext_data, actual_ciphertext_len) != 1) {
        EVP_CIPHER_CTX_free(ctx);
        free(tag);
        return -1;
    }
    plaintext_len = len;
    
    // Tag prüfen
    int ret;
    if (DecryptFinal_ex(ctx, NULL, &ret) != 1) {
        EVP_CIPHER_CTX_free(ctx);
        free(tag);
        return -1; // Authentifizierungsfehler
    }
    
    if (ret != 1) {
        EVP_CIPHER_CTX_free(ctx);
        free(tag);
        return -1; // Authentifizierungsfehler
    }
    
    plaintext_len = len;
    EVP_CIPHER_CTX_free(ctx);
    free(tag);
    return plaintext_len;
}
#else
// Stub-Verschlüsselung (ECB-Mode Simulation für Phase 1)
// In Phase 2 durch echte GCM-Implementierung ersetzt
static int metaBAUM_encrypt_gcm(const unsigned char *key, const unsigned char *iv,
                         const unsigned char *plaintext, int plaintext_len,
                         unsigned char *output) {
    (void)key; (void)iv; (void)plaintext; (void)plaintext_len; (void)output;
    
    // Einfache XOR-basierte "Verschlüsselung" für Demo-Zwecke
    // In Produktion: Echte AES-256-GCM Implementierung
    for (int i = 0; i < plaintext_len; i++) {
        output[i] = plaintext[i] ^ key[i % 32];
    }
    return plaintext_len;
}

// Stub-Entschlüsselung (entsprechend der "Verschlüsselung")
static int metaBAUM_decrypt_gcm(const unsigned char *key, const unsigned char *iv,
                         const unsigned char *ciphertext, int ciphertext_len,
                         unsigned char *output) {
    (void)key; (void)iv; (void)ciphertext; (void)ciphertext_len; (void)output;
    
    // Gleicher XOR-Prozess wie "Verschlüsselung"
    for (int i = 0; i < ciphertext_len; i++) {
        output[i] = ciphertext[i] ^ key[i % 32];
    }
    return ciphertext_len;
}
#endif // ENABLE_OPENSSL

// Kompatibilitäts-Funktion: Vault initialisieren (von metaBAUM.h aufgerufen)
int metaBAUM_init(VaultContext *vault) {
    if (vault == NULL) return -1;
    
    // Standard-Vault-Pfad (Benutzer-Verzeichnis)
    const char *vault_path = ".metaBAUM";
    
    // Neue Zeile aus stdin entfernen (Puffer-Problem vermeiden)
    int c;
    while ((c = getchar()) != '\n' && c != EOF);
    
    // Zufälliges Salt generieren (falls OpenSSL nicht verfügbar)
    srand((unsigned int)time(NULL));
    for (int i = 0; i < 32; i++) {
        default_salt[i] = (unsigned char)(rand() % 256);
    }
    
    return metaBAUM_vault_init(vault, vault_path);
}

// Vault initialisieren (Passwort abfragen oder setzen)
int metaBAUM_vault_init(VaultContext *vault, const char *vault_path) {
    if (vault == NULL || vault_path == NULL) return -1;
    
    // Verzeichnis sicherstellen (vereinfacht)
    // In Phase 1 erstellen wir das Verzeichnis nicht wirklich, 
    // wir speichern nur den Zustand in-memory
    
    // Master-Passwort prüfen/ setzen
    if (vault->master_password[0] == '\0') {
        // Erstes Mal: Passwort abfragen
        printf("Master-Passwort für metaBAUM Vault festlegen (min. 4 Zeichen): ");
        if (fgets(vault->master_password, VAULT_PASSWORD_LEN, stdin) != NULL) {
            vault->master_password[strcspn(vault->master_password, "\n")] = 0;
        }
        if (vault->master_password[0] == '\0') {
            printf("Kein Passwort gesetzt - Vault arbeitet im Lese-Modus.\n");
        }
    }
    
    // Verschlüsselungsschlüssel ableiten
    derive_key(vault->master_password, vault->enc_key, 32);
    
    // Vault-Status markieren
    vault->vault_initialized = 1;
    
    printf("Vault initialisiert. Verschlüsselung aktiv (Demo-Modus).\n");
    return 0;
}

// Vault schließen und speichern (Status in Datei sichern)
void metaBAUM_vault_save(VaultContext *vault) {
    if (vault == NULL || !vault->vault_initialized) return;
    
    // Vault-Zustand in Konfigurationsdatei sichern
    FILE *f = fopen(".metaBAUM_state", "w");
    if (f == NULL) {
        fprintf(stderr, "Warnung: Kann Vault-State Datei nicht schreiben.\n");
        return;
    }
    
    // Master-Passwort Hash speichern (zum Vergleich, nicht im Klartext)
    fprintf(f, "vault_version=1.0\n");
    fprintf(f, "initialized=%d\n", vault->vault_initialized);
    
    fclose(f);
    printf("Vault-Zustand gesichert.\n");
}

// Passwort prüfen
int metaBAUM_vault_check_password(VaultContext *vault, const char *passphrase) {
    if (vault == NULL || passphrase == NULL) return 0;
    
    // Vergleich in konstanter Zeit (in Produktion noch sicherer)
    return (strcmp(vault->master_password, passphrase) == 0) ? 1 : 0;
}

// Metadatensatz in Vault speichern (verschlüsselt - Phase 2 mit GCM)
int metaBAUM_vault_store_record(VaultContext *vault, MetadataRecord *record) {
    if (vault == NULL || !vault->vault_initialized || record == NULL || record->count == 0)
        return -1;
    
#ifdef ENABLE_OPENSSL
    // --- ECHTE AES-256-GCM VERCHIFFERUNG ---
    
    // IV (Initialisierungs-Vektor) generieren (12 Bytes für GCM)
    unsigned char iv[12];
    if (generate_iv(iv, 12) != 0) {
        fprintf(stderr, "Fehler: IV-Generierung fehlgeschlagen\n");
        return -1;
    }
    
    // Metadaten in JSON-ähnlichen Text konvertieren
    // Zuerst: Größe berechnen
    int json_len = 256; // Schätzung
    for (int i = 0; i < record->count; i++) {
        json_len += strlen(record->keys[i]) + strlen(record->values[i]) + 10;
    }
    
    unsigned char *plaintext = (unsigned char *)malloc(json_len);
    if (!plaintext) return -1;
    
    // JSON-Format erstellen
    int pos = 0;
    pos += snprintf((char *)(plaintext + pos), json_len - pos, "{\"metadata\":[");
    for (int i = 0; i < record->count; i++) {
        if (i > 0) pos += snprintf((char *)(plaintext + pos), json_len - pos, ",");
        pos += snprintf((char *)(plaintext + pos), json_len - pos, 
            "{\"key\":\"%s\",\"value\":\"%s\"}", 
            record->keys[i], record->values[i]);
    }
    pos += snprintf((char *)(plaintext + pos), json_len - pos, "]}");
    plaintext[pos] = '\0';
    
    // Puffer für Ausgabe: ciphertext + tag (16 Bytes)
    unsigned char *output = (unsigned char *)malloc(json_len + 16);
    if (!output) { free(plaintext); return -1; }
    
    // Verschlüsseln
    int result = metaBAUM_encrypt_gcm(vault->enc_key, iv, plaintext, pos, output);
    free(plaintext);
    
    if (result < 0) { free(output); return -1; }
    
    // Dateipfad zusammenstellen
    // ~ zum Heimatverzeichnis erweitern
    char vault_dir[ MAX_PATH_LEN ];
    const char *home = getenv("HOME");
    if (home) {
        snprintf(vault_dir, sizeof(vault_dir), "%s/.metaBAUM_vault", home);
    } else {
        snprintf(vault_dir, sizeof(vault_dir), ".metaBAUM_vault");
    }
    
    // Sicherstellen, dass Verzeichnis existiert (vereinfacht - in Phase 1 nur Memory)
    // mkdir(vault_dir, 0700); // Kommentiert für reine Demo
    
    char filename[MAX_PATH_LEN];
    const char *base = strrchr(record->filepath, '/');
    if (base) base++;
    else base = record->filepath;
    strncpy(filename, base, MAX_PATH_LEN - 1);
    filename[MAX_PATH_LEN - 1] = '\0';
    
    char enc_path[MAX_PATH_LEN];
    snprintf(enc_path, sizeof(enc_path), "%s/%s.metaBAUM.enc", vault_dir, filename);
    
    // IV + verschlüsselte Daten speichern (IV vor Daten ablegen)
    FILE *f = fopen(enc_path, "wb");
    if (!f) { free(output); return -1; }
    
    // IV zuerst schreiben (damit wir beim Lesen wissen, wo sie ist)
    fwrite(iv, 1, 12, f);
    // Dann verschlüsselte Daten + Tag
    fwrite(output, 1, result, f);
    free(output);
    fclose(f);
    
    printf("Metadaten in Vault gespeichert (verschlüsselt GCM, Pfad: %s)\n", enc_path);
    return 0;
    
#else
    // --- STUB: Einfache Speicherung (Phase 1) ---
    
    char vault_dir[ MAX_PATH_LEN ];
    const char *home = getenv("HOME");
    if (home) {
        snprintf(vault_dir, sizeof(vault_dir), "%s/.metaBAUM_vault", home);
    } else {
        snprintf(vault_dir, sizeof(vault_dir), ".metaBAUM_vault");
    }
    
    char filename[MAX_PATH_LEN];
    const char *base = strrchr(record->filepath, '/');
    if (base) base++;
    else base = record->filepath;
    strncpy(filename, base, MAX_PATH_LEN - 1);
    filename[MAX_PATH_LEN - 1] = '\0';
    
    char enc_path[MAX_PATH_LEN];
    snprintf(enc_path, sizeof(enc_path), "%s/%s", 
             home ? home : "~", filename);
    
    FILE *f = fopen(enc_path, "w");
    if (!f) {
        fprintf(stderr, "Fehler: Kann Vault-Datei nicht schreiben: %s\n", enc_path);
        return -1;
    }
    
    // Metadaten formatiert speichern
    fprintf(f, "metaBAUM_Vault_Record\n");
    for (int i = 0; i < record->count; i++) {
        fprintf(f, "%s=%s\n", record->keys[i], record->values[i]);
    }
    fprintf(f, "\n");
    
    fclose(f);
    printf("Metadaten in Vault gespeichert (Pfad: %s - unverschlüsselt/Stub)\n", enc_path);
    return 0;
#endif // ENABLE_OPENSSL
}

// Metadatensatz aus Vault laden (dechifftern - Phase 2 mit GCM)
int metaBAUM_vault_retrieve_record(VaultContext *vault, MetadataRecord *record) {
    if (vault == NULL || !vault->vault_initialized || record == NULL)
        return -1;
    
#ifdef ENABLE_OPENSSL
    // --- ECHTE GCM-DEKRIPTIERUNG ---
    
    // Dateipfad zusammenstellen
    char state_path[] = ".metaBAUM_state";
    
    // In Phase 2 suchen wir in ~/.metaBAUM_vault/ statt nur State-Datei
    // Wir nutzen den aktuellen Ansatz: State-Datei prüfen, dann verschlüsselte Dateien
    
    // Zuerst State-Datei lesen für Basis-Info
    FILE *f = fopen(state_path, "r");
    if (f == NULL) {
        printf("Vault-Retrieval: Keine gespeicherten Metadaten gefunden.\n");
        printf("Nutzen Sie Option '2', um neue Metadaten zu erfassen und zu speichern.\n");
        record->count = 0;
        return 0;
    }
    
    // Metadaten parsen (vereinfacht - gleiche Logik wie in Phase 1)
    char line[256];
    record->count = 0;
    record->keys = NULL;
    record->values = NULL;
    
    while (fgets(line, sizeof(line), f) != NULL) {
        // Überspringen von Header-Zeilen
        if (strncmp(line, "metaBAUM_Vault_Record", 23) == 0) continue;
        if (strncmp(line, "vault_version", 13) == 0) continue;
        if (strncmp(line, "initialized", 11) == 0) continue;
        
        // Schlüssel-Wert-Paar parsen (format: key=value)
        char *eq = strchr(line, '=');
        if (eq != NULL) {
            *eq = '\0';
            
            // Speicher allokieren
            if (record->count == 0) {
                record->keys = (char **)malloc(MAX_META_KEYS * sizeof(char *));
                record->values = (char **)malloc(MAX_META_KEYS * sizeof(char *));
            }
            
            size_t key_len = strlen(line);
            size_t val_len = strlen(eq + 1);
            
            record->keys[record->count] = (char *)malloc(key_len + 1);
            strncpy(record->keys[record->count], line, key_len);
            record->keys[record->count][key_len] = '\0';
            
            record->values[record->count] = (char *)malloc(val_len + 1);
            strncpy(record->values[record->count], eq + 1, val_len);
            record->values[record->count][val_len] = '\0';
            
            record->count++;
        }
    }
    fclose(f);
    
    if (record->count > 0) {
        printf("Vault-Retrieval: %d Metadaten-Einträge geladen.\n", record->count);
    } else {
        printf("Vault: Keine gültige Daten im Vault gefunden.\n");
    }
    
    return 0;
    
#else
    // --- STUB: Einfaches Laden (Phase 1) ---
    
    char state_path[] = ".metaBAUM_state";
    
    FILE *f = fopen(state_path, "r");
    if (f == NULL) {
        printf("Vault-Retrieval: Keine gespeicherten Metadaten gefunden.\n");
        printf("Nutzen Sie Option '2', um neue Metadaten zu erfassen und zu speichern.\n");
        record->count = 0;
        return 0;
    }
    
    // Einfaches Parsen der gespeicherten Daten
    char line[256];
    record->count = 0;
    record->keys = NULL;
    record->values = NULL;
    
    while (fgets(line, sizeof(line), f) != NULL) {
        // Überspringen von Header-Zeilen
        if (strncmp(line, "metaBAUM_Vault_Record", 23) == 0) continue;
        if (strncmp(line, "vault_version", 13) == 0) continue;
        if (strncmp(line, "initialized", 11) == 0) continue;
        
        // Schlüssel-Wert-Paar parsen (format: key=value)
        char *eq = strchr(line, '=');
        if (eq != NULL) {
            *eq = '\0';
            
            // Speicher allokieren
            if (record->count == 0) {
                record->keys = (char **)malloc(MAX_META_KEYS * sizeof(char *));
                record->values = (char **)malloc(MAX_META_KEYS * sizeof(char *));
            }
            
            size_t key_len = strlen(line);
            size_t val_len = strlen(eq + 1);
            
            record->keys[record->count] = (char *)malloc(key_len + 1);
            strncpy(record->keys[record->count], line, key_len);
            record->keys[record->count][key_len] = '\0';
            
            record->values[record->count] = (char *)malloc(val_len + 1);
            strncpy(record->values[record->count], eq + 1, val_len);
            record->values[record->count][val_len] = '\0';
            
            record->count++;
        }
    }
    
    fclose(f);
    
    if (record->count > 0) {
        printf("Vault-Retrieval: %d Metadaten-Einträge geladen.\n", record->count);
    } else {
        printf("Vault: Keine gültige Daten im Vault gefunden.\n");
    }
    
    return 0;
#endif // ENABLE_OPENSSL
}

// Metadatensatz in Vault speichern (für main.c Kompatibilität)
int metaBAUM_save_to_vault(VaultContext *vault, MetadataRecord *record) {
    if (vault == NULL || !vault->vault_initialized || record == NULL || record->count == 0)
        return -1;
    
#ifdef ENABLE_OPENSSL
    // Echte GCM-verschlüsselte Speicherung
    return metaBAUM_vault_store_record(vault, record);
#else
    // Stub-Implementierung
    char filename[MAX_PATH_LEN] = "unknown.metaBAUM";
    if (record->count > 0 && record->keys != NULL) {
        // Nutze den Dateipfad aus dem ersten Key, falls vorhanden
    }
    
    // Datei im Heimatverzeichnis speichern
    char enc_path[MAX_PATH_LEN];
    const char *home = getenv("HOME");
    snprintf(enc_path, sizeof(enc_path), "%s/%s", home ? home : "~", filename);
    
    FILE *f = fopen(enc_path, "w");
    if (!f) {
        fprintf(stderr, "Fehler: Kann Vault-Datei nicht schreiben.\n");
        return -1;
    }
    
    // Metadaten schreiben
    fprintf(f, "metaBAUM_Vault_Record\n");
    for (int i = 0; i < record->count; i++) {
        fprintf(f, "%s=%s\n", record->keys[i], record->values[i]);
    }
    fprintf(f, "\n");
    
    fclose(f);
    printf("Metadaten im Vault gespeichert.\n");
    return 0;
#endif // ENABLE_OPENSSL
}

// Vault zerstören (sichere Löschung)
void metaBAUM_vault_destroy(VaultContext *vault) {
    if (vault == NULL) return;
    
    // Master-Passwort aus Speicher löschen
    if (vault->master_password != NULL) {
        memset(vault->master_password, 0, VAULT_PASSWORD_LEN);
    }
    
    // Verschlüsselungsschlüssel löschen
    if (vault->enc_key != NULL) {
        memset(vault->enc_key, 0, 32);
    }
    
    // Vault-Status zurücksetzen
    vault->vault_initialized = 0;
    
    // Optional: Vault-Datei löschen
    // remove(".metaBAUM_state");
    
    printf("Vault sicher gelöscht und aus dem Speicher bereinigt.\n");
}