#include "metaBAUM.h"
#include "metadata.h"
#include "vault.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <signal.h>
#include <ctype.h>

// Globale Variable für sauberes Beenden
static volatile sig_atomic_t run_flag = 1;

// Signal-Handler Funktion (C-kompatibel)
void handle_sigint(int sig) {
    (void)sig; // Parameter unbenutzt
    run_flag = 0;
}

// Vault-Kontext global (für einfache Phase-1/Nutzer-1-Nutzung)
VaultContext vault;
int vault_initialized = 0;

// Puffer für sichere Eingabe
#define INPUT_BUFFER_SIZE 256

// Sichere Ganzzahl-Eingabe mit Validierung
int read_integer_input(const char *prompt) {
    char input[INPUT_BUFFER_SIZE];
    
    printf("%s", prompt);
    if (fgets(input, sizeof(input), stdin) == NULL) {
        return 0; // Default bei Abbruch
    }
    
    // Newline entfernen
    input[strcspn(input, "\n")] = '\0';
    
    // Auf gültige Integer prüfen (negative Zahlen und große Zahlen ablehnen)
    char *endptr;
    long value = strtol(input, &endptr, 10);
    
    // Prüfen, ob die gesamte Eingabe eine gültige Zahl war
    if (*endptr != '\0') {
        printf("Ungültige Eingabe: Bitte ganze Zahl eingeben.\n");
        return read_integer_input(prompt); // Rekursiv nachfragen
    }
    
    // Realistischen Bereich prüfen (0-999 für Feldnummern)
    if (value < 0 || value > 999) {
        printf("Zahl außerhalb des gültigen Bereichs (0-999).\n");
        return read_integer_input(prompt);
    }
    
    return (int)value;
}

// Neue Zeile aus stdin entfernen (Puffer-Problem vermeiden)
void clear_stdin_buffer() {
    int c;
    while ((c = getchar()) != '\n' && c != EOF);
}

// CLI Menü Anzeige
void show_main_menu() {
    printf("\n=== metaBAUM v1.0 Phase 3 ===\n");
    printf("1. Verzeichnis scannen\n");
    printf("2. Einzeldatei verarbeiten\n");
    printf("3. Metadaten im Vault anzeigen\n");
    printf("4. Einstellungen (Vault Passwort)\n");
    printf("5. Batch-Verarbeitung\n");
    printf("0. Beenden\n");
    printf("Auswahl: ");
}

// Verzeichnis rekursiv scannen und Metadaten extrahieren
void scan_directory(const char *dir_path) {
    DIR *dir;
    struct dirent *entry;
    struct stat statbuf;
    
    if ((dir = opendir(dir_path)) == NULL) {
        printf("Fehler: Kann Verzeichnis nicht oeffnen\n");
        return;
    }
    
    while ((entry = readdir(dir)) != NULL) {
        // . und .. überspringen
        if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, ".."))
            continue;
        
        char path[MAX_PATH_LEN];
        snprintf(path, sizeof(path), "%s/%s", dir_path, entry->d_name);
        
        if (stat(path, &statbuf) == -1)
            continue;
        
        // Bei Verzeichnissen rekursiv durchsuchen
        if (S_ISDIR(statbuf.st_mode)) {
            scan_directory(path);
            continue;
        }
        
        // Format prüfen (Bild-Formate bevorzugt)
        const char *fmt = metaBAUM_detect_format(path);
        if (fmt != NULL && 
            (strcmp(fmt, "JPEG") == 0 || strcmp(fmt, "PNG") == 0 || 
             strcmp(fmt, "TIFF") == 0 || strcmp(fmt, "WebP") == 0)) {
            
            // Metadaten extrahieren
            MetadataRecord rec = metaBAUM_extract_all(path);
            
            if (rec.count > 0) {
                printf("\n[%s] %s (%d Metadaten-Felder)", fmt, entry->d_name, rec.count);
                
                // Erste 3 Felder als Vorschau anzeigen
                int i;
                for (i = 0; i < rec.count && i < 3; i++) {
                    printf("\n  - %s: %s", rec.keys[i], rec.values[i]);
                }
                if (rec.count > 3)
                    printf("\n  ... und %d weitere Felder", rec.count - 3);
                
                // Memory freigeben
                metaBAUM_free_record(&rec);
            }
        }
    }
    closedir(dir);
}

// Datei einzeln verarbeiten
void process_single_file(const char *filepath) {
    if (filepath == NULL) return;
    
    MetadataRecord rec = metaBAUM_extract_all(filepath);
    if (rec.count > 0) {
        printf("\nMetadaten von %s:\n", filepath);
        for (int i = 0; i < rec.count; i++) {
            printf("  [%d] %s: %s\n", i+1, rec.keys[i], rec.values[i]);
        }
        
        // Option zum Entfernen bestimmter Felder
        printf("Feldernummer zum Entfernen (0 = keines): ");
        int field_num;
        if (read_integer_input("") == field_num && field_num >= 0 && field_num <= rec.count) {
            // Feld entfernen
            int result = metaBAUM_remove_field(&rec, rec.keys[field_num-1]);
            if (result == 0) {
                printf("Feld '%s' entfernt.\n", rec.keys[field_num-1]);
            } else {
                printf("Fehler: Feld nicht gefunden.\n");
            }
        }
        
        // Neue Metadaten nach Entfernung anzeigen
        printf("\neNeue Metadaten nach Entfernung:\n");
        for (int i = 0; i < rec.count; i++) {
            printf("  [%d] %s: %s\n", i+1, rec.keys[i], rec.values[i]);
        }
        
        // In Vault speichern (optional - wenn Vault initialisiert)
        if (vault_initialized) {
            metaBAUM_save_to_vault(&vault, &rec);
        }
        
        metaBAUM_free_record(&rec);
        
        printf("\nDruecken Sie Enter zum Fortfahren...");
        clear_stdin_buffer();
        getchar(); // Enter warten
    } else {
        printf("Keine supportenen Metadaten in dieser Datei gefunden.\n");
        printf("Unterstützte Formate: JPEG, PNG, TIFF, WebP\n");
        printf("\nDruecken Sie Enter zum Fortfahren...");
        getchar();
    }
    
    // Rest vom Inputpuffer entfernen
    clear_stdin_buffer();
}

// Hauptfunktion (CLI-Modus, funktioniert ohne ncurses)
int main(int argc, char *argv[]) {
    char choice;
    char dir_path[MAX_PATH_LEN];
    char filepath[MAX_PATH_LEN];
    
    // Signal Handler registrieren für Ctrl+C
    signal(SIGINT, handle_sigint);
    
    // Vault initialisieren (erstmal ohne Passphrase, kann später über Menu gesetzt werden)
    if (metaBAUM_init(&vault) != 0) {
        fprintf(stderr, "Warnung: Vault Initialisierung fehlgeschlagen - lauf im Lese-Modus.\n");
    }
    vault_initialized = (vault.vault_initialized == 1) ? 1 : 0;
    
    printf("Willkommen bei metaBAUM Phase 3\n");
    printf("Alle Daten bleiben auf diesem Gerät. Keine Telemetrie, kein Server.\n\n");
    
    do {
        show_main_menu();
        fflush(stdout); // Sicherstellen, dass Menu sofort angezeigt wird
        
        // Problemeise Eingabe lesen
        choice = '0'; // Default
        if (read_integer_input("") >= 0 && read_integer_input("") <= 5) {
            choice = '0' + read_integer_input(""); // Einfacher Weg: lies Eingabe zweimal
        } else {
            choice = '0'; // Fallback
        }
        
        // Alternative einfache Lesemethode:
        // choice = getchar();
        // clear_stdin_buffer();
        
        switch (choice) {
            case '1':
                printf("Pfad des Verzeichnisses eingeben: ");
                if (fgets(dir_path, sizeof(dir_path), stdin) != NULL) {
                    dir_path[strcspn(dir_path, "\n")] = 0;
                    // Pfad bereinigen
                    // utils_normalize_path(dir_path); // Kommentiert, falls nicht vorhanden
                    
                    printf("Scanne Verzeichnis nach Metadaten...\n");
                    scan_directory(dir_path);
                }
                printf("\nDruecken Sie Enter zum Fortfahren...");
                getchar();
                break;
                
            case '2':
                printf("Pfad der Datei eingeben: ");
                if (fgets(filepath, sizeof(filepath), stdin) != NULL) {
                    filepath[strcspn(filepath, "\n")] = 0;
                    // utils_normalize_path(filepath);
                    
                    process_single_file(filepath);
                }
                break;
                
            case '3':
                if (vault_initialized) {
                    printf("Vault-Inhalt:\n");
                    printf("  - Vault ist aktiviert und verschlüsselt.\n");
                    printf("  - Gespeicherte Datensaetze: Zählt in Phase 3 advanced.\n");
                    printf("  - Nutzen Sie Option '2', um Metadaten zu erfassen und zu speichern.\n");
                } else {
                    printf("Vault nicht initialisiert. Wahlen Sie Option '4' um Passwort zu setzen.\n");
                }
                printf("\nDruecken Sie Enter zum Fortfahren...");
                getchar();
                break;
                
            case '4':
                printf("Vault-Einstellungen und Passwort-Setup\n");
                printf("Master-Passwort festellen (enter fuer keine Verschlüsselung): ");
                char pass[128];
                if (fgets(pass, sizeof(pass), stdin) != NULL) {
                    pass[strcspn(pass, "\n")] = 0;
                    if (strlen(pass) > 0) {
                        // Passwort im Vault setzen
                        strncpy(vault.master_password, pass, VAULT_PASSWORD_LEN - 1);
                        vault.master_password[VAULT_PASSWORD_LEN - 1] = '\0';
                        vault.vault_initialized = 1;
                        printf("Passwort gesetzt. Vault ist nun geschuetzt.\n");
                    } else {
                        printf("Kein Passwort gesetzt. Vault arbeitet im Lese-Modus.\n");
                        vault_initialized = 0;
                    }
                }
                printf("\nDruecken Sie Enter zum Fortfahren...");
                getchar();
                break;
                
            case '5': // NEU: Batch-Verarbeitung
                printf("Batch-Verarbeitung des Verzeichnisses\n");
                printf("Pfad des Verzeichnisses eingeben: ");
                if (fgets(dir_path, sizeof(dir_path), stdin) != NULL) {
                    dir_path[strcspn(dir_path, "\n")] = 0;
                    utils_normalize_path(dir_path);
                    
                    printf("Verarbeite Verzeichnis nach Metadaten...\n");
                    scan_directory(dir_path);
                    printf("Batch-Verarbeitung abgeschlossen.\n");
                }
                printf("\nDruecken Sie Enter zum Fortfahren...");
                getchar();
                break;
                
            case '0':
                printf("metaBAUM wird beendet. Bis nächsten Mal!\n");
                run_flag = 0;
                break;
                
            default:
                printf("Ungültige Auswahl. Bitte 0-5 eingeben.\n");
                printf("Druecken Sie Enter zum Fortfahren...");
                getchar();
                break;
        }
    } while (run_flag);
    
    // Aufräumen
    printf("Auf Wiedersehen!\n");
    return 0;
}