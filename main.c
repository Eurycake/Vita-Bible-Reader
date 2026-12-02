
#include <vita2d.h>
#include <psp2/ctrl.h>
#include <psp2/touch.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/io/stat.h>
#include <psp2/io/dirent.h>
#include <psp2/io/fcntl.h>
#include <psp2/sysmodule.h>
#include <psp2/net/net.h>
#include <psp2/net/netctl.h>
#include <psp2/net/http.h>
#include <psp2/ime_dialog.h>
#include <psp2/common_dialog.h>
#include <psp2/rtc.h>
#include <psp2/power.h>
#include <psp2/kernel/threadmgr.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include <openssl/ssl.h>
#include <openssl/bio.h>
#include <openssl/err.h>

int sceSslInit(unsigned int poolSize);

#define SCR_W 960
#define SCR_H 544
#define HEADER_H 40
#define FOOTER_H 18
#define DATA_DIR "ux0:data/VitaBible"
#define STATE_FILE DATA_DIR "/state.txt"
#define MARKS_FILE DATA_DIR "/marks.txt"
#define SOURCE_FILE DATA_DIR "/source.txt"
#define CUSTOM_SOURCES_FILE DATA_DIR "/custom_sources.txt"
#define GH_CACHE_DIR DATA_DIR "/gh_cache"
#define IMPORT_DIR DATA_DIR "/import"
#define DEFAULT_BASE "https://raw.githubusercontent.com/seven1m/open-bibles/master/"

int _newlib_heap_size_user = 96 * 1024 * 1024;

static const char *BOOKS[73] = {
	"Genesis", "Exodus", "Leviticus", "Numbers", "Deuteronomy", "Joshua", "Judges", "Ruth",
	"1 Samuel", "2 Samuel", "1 Kings", "2 Kings", "1 Chronicles", "2 Chronicles", "Ezra",
	"Nehemiah", "Esther", "Job", "Psalms", "Proverbs", "Ecclesiastes", "Song of Solomon",
	"Isaiah", "Jeremiah", "Lamentations", "Ezekiel", "Daniel", "Hosea", "Joel", "Amos",
	"Obadiah", "Jonah", "Micah", "Nahum", "Habakkuk", "Zephaniah", "Haggai", "Zechariah",
	"Malachi", "Matthew", "Mark", "Luke", "John", "Acts", "Romans", "1 Corinthians",
	"2 Corinthians", "Galatians", "Ephesians", "Philippians", "Colossians", "1 Thessalonians",
	"2 Thessalonians", "1 Timothy", "2 Timothy", "Titus", "Philemon", "Hebrews", "James",
	"1 Peter", "2 Peter", "1 John", "2 John", "3 John", "Jude", "Revelation",
	"Tobit", "Judith", "Wisdom", "Sirach", "Baruch", "1 Maccabees", "2 Maccabees"};

static const short VOTD[][3] = {
	{43, 3, 16}, {19, 23, 1}, {45, 8, 28}, {50, 4, 13}, {20, 3, 5}, {24, 29, 11}, {6, 1, 9},
	{23, 41, 10}, {40, 11, 28}, {46, 13, 4}, {19, 46, 1}, {45, 12, 2}, {49, 2, 8}, {58, 11, 1},
	{59, 1, 2}, {62, 4, 19}, {19, 119, 105}, {23, 40, 31}, {40, 6, 33}, {43, 14, 6}, {1, 1, 1},
	{19, 27, 1}, {55, 1, 7}, {52, 5, 16}, {19, 91, 1}, {20, 16, 3}, {43, 1, 1}, {45, 5, 8},
	{47, 5, 17}, {51, 3, 23}};
#define NVOTD ((int)(sizeof(VOTD) / sizeof(VOTD[0])))

// ---- Data Model
typedef struct { unsigned char b, c, v; const char *t; } Verse;
typedef struct {
	char *buf; Verse *v; int n;
	int chStart[74][152], chCount[74][152], nCh[74];
	char file[96], lang[40], ver[56], status[48];
} Bible;

typedef struct { char file[400], lang[40], ver[56]; int kb, popular, sel; } Source;
typedef struct { char file[96], lang[40], ver[56], status[48]; } Installed;
typedef struct { char kind; short b, c, v, v2; char col; long long ts; } Mark;
typedef struct { short b, c, v; char t[180]; } Note;
typedef struct { const char *s; int line, len, verse, x, w; unsigned char sup, style; } Word;
typedef struct { const char *s; int len, verse, vown, style; short tb, tc; } Line;
static char g_supStr[256][8];

static Bible g_bib[2];
static int nbk(void) { for (int b = 73; b > 66; b--) if (g_bib[0].nCh[b]) return 73; return 66; }
static int g_cmp = -1;
static Source *g_src; static int g_nsrc;
static Installed g_inst[96]; static int g_ninst;
static Mark g_marks[3000]; static int g_nmarks;
static Note g_notes[500]; static int g_nnotes;
static Line *g_lines; static int g_nlines, g_capLines;

#include "guide_data.h"

enum { S_HOME, S_BOOKS, S_CHAPTERS, S_READ, S_LANG, S_VER, S_LIST, S_SETTINGS, S_SETUP, S_DISCOVER, S_LOCAL, S_CARDS, S_GUIDE, S_GUIDE_LESSON };
enum { LK_VERSIONS, LK_CMP, LK_SEARCH, LK_MARKS, LK_SESS };

static vita2d_pgf *g_font;
static vita2d_pvf *g_pvf;
#define FONT_MAX_PX 48
static unsigned char *g_ttfBuf[5];
static unsigned int g_ttfLen[5];
static FT_Library g_ftLib;
static FT_Face g_ftFace[2];
static vita2d_font *g_vf[5][FONT_MAX_PX + 1];
#define N_SCRIPT_FONTS 13
static unsigned char *g_sfBuf[N_SCRIPT_FONTS];
static unsigned int g_sfLen[N_SCRIPT_FONTS];
static unsigned char g_sfTried[N_SCRIPT_FONTS];
static vita2d_font *g_sfFont[N_SCRIPT_FONTS][FONT_MAX_PX + 1];
static unsigned char g_sysSeen[1024];
static int g_sysGlyphCount;
static int g_sysResetPending;
static unsigned int g_sysLastResetKey;
static int g_sysCjkAdv[3][FONT_MAX_PX + 1];
static int g_screen = S_HOME, g_prim = -1;
static int g_book = 43, g_chap = 1, g_cur = 1;
static int g_night = 0, g_sizeIdx = 3, g_insecure = 0;
static float g_scroll = 0;
static int g_sel = 0, g_top = 0;

static int g_prevScreen = -1;
static int g_scrSel[14], g_scrTop[14], g_scrInit[14];
static int g_listKind;
static int g_lstSel[2], g_lstTop[2], g_lstInit[2];
static int g_setupHasBack = 0;
static int g_inSetup = 0, g_setupFromHome = 0;

#define SETUP_BACK() (g_inSetup && !g_setupHasBack)
#define LANG_OFF() (SETUP_BACK() ? 0 : 1)

static char g_guideNotes[GUIDE_COUNT][256];
static int g_guideSel = 0;
static int g_guideCol = 0;
static int g_guideIdx = 0;
static int g_glSel = 0;
static int g_glScroll = 0, g_glMaxScroll = 0;
static int g_glCardY[12], g_glCardH[12], g_glCardCount = 0;
static char *g_guideLangBuf = NULL;
static int g_guideLoadedLang = -1;
static const char *g_guideUi[GT_COUNT];
static GuideLesson g_guideCur[GUIDE_COUNT];
static const char *gtr(int id);
static const GuideLesson *guide_lesson(int idx);

static void save_screen_pos(int scr)
{
	if (scr < 0 || scr >= 14) return;
	g_scrSel[scr] = g_sel;
	g_scrTop[scr] = g_top;
	g_scrInit[scr] = 1;
	if (scr == S_LIST && g_listKind >= 0 && g_listKind <= LK_CMP) {
		g_lstSel[g_listKind] = g_sel;
		g_lstTop[g_listKind] = g_top;
		g_lstInit[g_listKind] = 1;
	}
}

static void nav_to_screen(int dst, int resetPos)
{
	if (dst < 0 || dst >= 14) return;
	if (g_screen >= 0 && g_screen < 14 && g_screen != S_READ && g_screen != S_HOME && g_screen != S_SETUP) {
		save_screen_pos(g_screen);
	}
	g_prevScreen = g_screen;
	g_screen = dst;
	if (resetPos || !g_scrInit[dst]) {
		g_sel = 0;
		g_top = 0;
	} else {
		g_sel = g_scrSel[dst];
		g_top = g_scrTop[dst];
	}
}

static void open_list(int kind)
{
	if (g_screen >= 0 && g_screen < 14 && g_screen != S_READ && g_screen != S_HOME && g_screen != S_SETUP)
		save_screen_pos(g_screen);
	g_prevScreen = g_screen;
	g_listKind = kind;
	if (kind >= 0 && kind <= LK_CMP && g_lstInit[kind]) { g_sel = g_lstSel[kind]; g_top = g_lstTop[kind]; }
	else { g_sel = 0; g_top = 0; }
	g_screen = S_LIST;
}

static char g_filter[64];
static char g_base[256] = DEFAULT_BASE;
static char g_msg[160];
static int g_off = 0;
static int g_layout = 2, g_bold = 0, g_page = 0, g_theme = 0;
static int g_appLang = 0, g_inCurlTex = 0, g_votdPop = 0;
static int g_ui = 0, g_popSel = 0, g_setSel = 0;
static int g_verseBar = 0;
static int g_selActive, g_selA, g_selB;
static int g_animActive;
static float g_dragX;
static char g_toast[80]; static int g_toastT;
static int g_tNow, g_tStart, g_tRel, g_tx, g_ty, g_flushInput;
#define NSIZES 8
static const float SIZES[NSIZES] = {0.8f, 0.9f, 1.0f, 1.1f, 1.25f, 1.4f, 1.6f, 1.8f};

typedef struct { char text[170]; int b, c, v, v2, kind; long long ts; } Row;
typedef struct { int b, c, v; long long saved, read; } Sess;
#define MAX_SESS 20
static Sess g_sess[MAX_SESS];
static int g_nsess = 0;
static long long g_lastRead = 0;
static int g_activeSess = -1;
static int g_loading = 0;
static void save_all(void);
static void sess_sync_active(void);
static long long now_local(void)
{
	SceDateTime d; SceRtcTick t;
	sceRtcGetCurrentClockLocalTime(&d); sceRtcGetTick(&d, &t);
	return (long long)t.tick;
}
static void fmt_time(long long tk, char *o, int sz)
{
	static const char *M[12] = {"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};
	if (tk <= 0) { snprintf(o, sz, "-"); return; }
	SceDateTime d; SceRtcTick t; t.tick = (unsigned long long)tk; sceRtcSetTick(&d, &t);
	snprintf(o, sz, "%02d %s %d %02d:%02d", d.day, M[(d.month >= 1 && d.month <= 12) ? d.month - 1 : 0], d.year, d.hour, d.minute);
}
static void fmt_date(long long tk, char *o, int sz)
{
	static const char *M[12] = {"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};
	if (tk <= 0) { snprintf(o, sz, "-"); return; }
	SceDateTime d; SceRtcTick t; t.tick = (unsigned long long)tk; sceRtcSetTick(&d, &t);
	snprintf(o, sz, "%02d %s %d", d.day, M[(d.month >= 1 && d.month <= 12) ? d.month - 1 : 0], d.year);
}
static Row *g_rows; static int g_nrows;

// ---- UI Translations
#define N_APP_LANGS 44
static const char *APP_LANG_NAMES[N_APP_LANGS] = {"English", "Español", "Português", "Français", "Deutsch", "Italiano", "Polski", "Nederlands", "Română", "Magyar", "Čeština", "Slovenčina", "Hrvatski", "Srpski", "Slovenščina", "Svenska", "Norsk", "Dansk", "Suomi", "Latviešu", "Lietuvių", "Eesti", "Català", "Русский", "Українська", "Български", "Türkçe", "Tagalog", "Cebuano", "Ilonggo", "Ilokano", "Waray", "Bahasa Indonesia", "Bahasa Melayu", "Tiếng Việt", "Kiswahili", "Afrikaans", "Yoruba", "Igbo", "isiZulu", "Shona", "Chichewa", "Malagasy", "Kreyòl Ayisyen"};
enum {
		T_APP_TITLE, T_SEARCH_PH, T_VOTD, T_QUICK_CARDS, T_READING_PLAN, T_BOOKMARKS, T_NOTES, T_HIGHLIGHTS,
	T_SAVED, T_CONTINUE, T_BROWSE_BOOKS, T_COMPARE_MODE, T_DOWNLOAD, T_SETTINGS, T_EXIT, T_OPEN,
	T_READ, T_SEARCH, T_DARK_MODE, T_LIGHT_MODE, T_BACK, T_HOME, T_CLOSE, T_CANCEL,
	T_OFF, T_ON, T_READER_SETTINGS, T_LAYOUT, T_TEXT_SIZE, T_BOLD_TEXT, T_THEME, T_SWITCH_VER,
	T_VER1, T_VER2, T_APP_LANG, T_UPDATE, T_UPDATE_SOON, T_UPDATE_MSG, T_INSTALLED_VER, T_PREV,
	T_NEXT, T_VERSIONS, T_COUNT
};
static const char *UI_STR[N_APP_LANGS][T_COUNT] = {

	{"Vita Bible Reader", "Search the Bible...", "VERSE OF THE DAY", "QUICK CARDS", "Reading Guide", "Bookmarks", "Notes", "Highlights", "saved", "Continue Reading", "Browse Books", "Parallel Mode", "Import", "Settings", "Exit", "Open", "Read", "Search", "Dark Mode", "Light Mode", "Back", "Home", "Close", "Cancel", "Off", "On", "Reader Settings", "Layout", "Text size", "Bold text", "Material theme", "Switch Version", "Version 1", "Version 2", "App Language", "Update", "Not available yet", "Online updates are not available yet.", "Installed versions", "Prev", "Next", "Versions"},

	{"Vita Lector Bíblico", "Buscar en la Biblia...", "VERSÍCULO DEL DÍA", "TARJETAS RÁPIDAS", "Guía de Lectura", "Marcadores", "Notas", "Resaltados", "guardados", "Seguir Leyendo", "Explorar Libros", "Modo Comparar", "Importar", "Ajustes", "Salir", "Abrir", "Leer", "Buscar", "Modo Oscuro", "Modo Claro", "Atrás", "Inicio", "Cerrar", "Cancelar", "No", "Sí", "Ajustes de Lectura", "Diseño", "Tamaño de texto", "Negrita", "Tema", "Cambiar Versión", "Versión 1", "Versión 2", "Idioma de la App", "Actualizar", "No disponible aún", "Las actualizaciones aún no están disponibles.", "Versiones instaladas", "Ant", "Sig", "Versiones"},

	{"Vita Leitor Bíblico", "Pesquisar na Bíblia...", "VERSÍCULO DO DIA", "CARTÕES RÁPIDOS", "Guia de Leitura", "Favoritos", "Notas", "Destaques", "salvos", "Continuar Lendo", "Explorar Livros", "Modo Comparar", "Importar", "Configurações", "Sair", "Abrir", "Ler", "Pesquisar", "Modo Escuro", "Modo Claro", "Voltar", "Início", "Fechar", "Cancelar", "Não", "Sim", "Config. de Leitura", "Layout", "Tamanho do texto", "Negrito", "Tema", "Trocar Versão", "Versão 1", "Versão 2", "Idioma do App", "Atualizar", "Ainda indisponível", "Atualizações ainda não estão disponíveis.", "Versões instaladas", "Ant", "Próx", "Versões"},

	{"Vita Lecteur Biblique", "Chercher dans la Bible...", "VERSET DU JOUR", "CARTES RAPIDES", "Guide de Lecture", "Signets", "Notes", "Surlignages", "enregistrés", "Continuer", "Parcourir les Livres", "Mode Comparer", "Importer", "Paramètres", "Quitter", "Ouvrir", "Lire", "Chercher", "Mode Sombre", "Mode Clair", "Retour", "Accueil", "Fermer", "Annuler", "Non", "Oui", "Paramètres de Lecture", "Disposition", "Taille du texte", "Gras", "Thème", "Changer de Version", "Version 1", "Version 2", "Langue de l'App", "Mise à jour", "Pas encore disponible", "Les mises à jour ne sont pas encore disponibles.", "Versions installées", "Préc", "Suiv", "Versions"},

	{"Vita Bibelleser", "Bibel durchsuchen...", "VERS DES TAGES", "SCHNELLKARTEN", "Leseführer", "Lesezeichen", "Notizen", "Markierungen", "gespeichert", "Weiterlesen", "Bücher durchsuchen", "Vergleichsmodus", "Importieren", "Einstellungen", "Beenden", "Öffnen", "Lesen", "Suchen", "Dunkelmodus", "Hellmodus", "Zurück", "Start", "Schließen", "Abbrechen", "Aus", "Ein", "Leseeinstellungen", "Layout", "Textgröße", "Fettgedruckt", "Design", "Version wechseln", "Version 1", "Version 2", "App-Sprache", "Aktualisieren", "Noch nicht verfügbar", "Online-Updates sind noch nicht verfügbar.", "Installierte Versionen", "Zurück", "Weiter", "Versionen"},

	{"Vita Lettore Biblico", "Cerca nella Bibbia...", "VERSETTO DEL GIORNO", "SCHEDE RAPIDE", "Guida alla Lettura", "Segnalibri", "Note", "Evidenziazioni", "salvati", "Continua Lettura", "Sfoglia Libri", "Modalità Confronto", "Importa", "Impostazioni", "Esci", "Apri", "Leggi", "Cerca", "Modalità Scura", "Modalità Chiara", "Indietro", "Home", "Chiudi", "Annulla", "No", "Sì", "Impostazioni Lettura", "Layout", "Dimensione testo", "Grassetto", "Tema", "Cambia Versione", "Versione 1", "Versione 2", "Lingua dell'App", "Aggiorna", "Non disponibile", "Gli aggiornamenti non sono ancora disponibili.", "Versioni installate", "Prec", "Succ", "Versioni"},

	{"Vita Czytnik Biblii", "Szukaj w Biblii...", "WERSET DNIA", "SZYBKIE KARTY", "Przewodnik Czytania", "Zakładki", "Notatki", "Zaznaczenia", "zapisane", "Czytaj Dalej", "Przeglądaj Księgi", "Tryb Porównania", "Importuj", "Ustawienia", "Wyjdź", "Otwórz", "Czytaj", "Szukaj", "Tryb Ciemny", "Tryb Jasny", "Wstecz", "Start", "Zamknij", "Anuluj", "Wył", "Wł", "Ustawienia Czytania", "Układ", "Rozmiar tekstu", "Pogrubienie", "Motyw", "Zmień Przekład", "Wersja 1", "Wersja 2", "Język Aplikacji", "Aktualizuj", "Jeszcze niedostępne", "Aktualizacje online nie są jeszcze dostępne.", "Zainstalowane wersje", "Poprz", "Nast", "Przekłady"},

	{"Vita Bijbellezer", "Zoek in de Bijbel...", "VERS VAN DE DAG", "SNELKAARTEN", "Leesgids", "Bladwijzers", "Notities", "Markeringen", "opgeslagen", "Verder Lezen", "Boeken Bladeren", "Vergelijkmodus", "Importeren", "Instellingen", "Afsluiten", "Openen", "Lezen", "Zoeken", "Donkere Modus", "Lichte Modus", "Terug", "Home", "Sluiten", "Annuleren", "Uit", "Aan", "Leesinstellingen", "Indeling", "Tekstgrootte", "Vetgedrukt", "Thema", "Versie Wisselen", "Versie 1", "Versie 2", "App-taal", "Bijwerken", "Nog niet beschikbaar", "Online updates zijn nog niet beschikbaar.", "Geïnstalleerde versies", "Vorige", "Volgende", "Versies"},

	{"Vita Cititor Biblic", "Caută în Biblie...", "VERSETUL ZILEI", "CARDURI RAPIDE", "Ghid de Citire", "Semne de carte", "Note", "Evidențieri", "salvate", "Continuă Citirea", "Răsfoiește Cărți", "Mod Comparare", "Importă", "Setări", "Ieșire", "Deschide", "Citește", "Caută", "Mod Întunecat", "Mod Luminos", "Înapoi", "Acasă", "Închide", "Anulează", "Oprit", "Pornit", "Setări Citire", "Aspect", "Mărime text", "Text aldin", "Temă", "Schimbă Versiunea", "Versiunea 1", "Versiunea 2", "Limba Aplicației", "Actualizare", "Indisponibil încă", "Actualizările online nu sunt disponibile încă.", "Versiuni instalate", "Ant", "Urm", "Versiuni"},

	{"Vita Bibliaolvasó", "Keresés a Bibliában...", "NAPI IGEVERS", "GYORSKÁRTYÁK", "Olvasási Útmutató", "Könyvjelzők", "Jegyzetek", "Kiemelések", "mentve", "Olvasás Folytatása", "Könyvek Böngészése", "Összehasonlítás", "Importálás", "Beállítások", "Kilépés", "Megnyitás", "Olvasás", "Keresés", "Sötét Mód", "Világos Mód", "Vissza", "Kezdőlap", "Bezárás", "Mégse", "Ki", "Be", "Olvasási Beállítások", "Elrendezés", "Betűméret", "Félkövér", "Téma", "Fordítás Váltása", "1. Fordítás", "2. Fordítás", "App Nyelve", "Frissítés", "Még nem elérhető", "Az online frissítések még nem elérhetők.", "Telepített fordítások", "Előző", "Köv", "Fordítások"},

	{"Vita Čtečka Bible", "Hledat v Bibli...", "VERŠ DNE", "RYCHLÉ KARTY", "Průvodce Čtením", "Záložky", "Poznámky", "Zvýraznění", "uloženo", "Pokračovat ve čtení", "Procházet Knihy", "Porovnání", "Importovat", "Nastavení", "Ukončit", "Otevřít", "Číst", "Hledat", "Tmavý Režim", "Světlý Režim", "Zpět", "Domů", "Zavřít", "Zrušit", "Vyp", "Zap", "Nastavení Čtení", "Rozložení", "Velikost textu", "Tučné písmo", "Motiv", "Přepnout Překlad", "Verze 1", "Verze 2", "Jazyk Aplikace", "Aktualizace", "Zatím nedostupné", "Online aktualizace zatím nejsou dostupné.", "Nainstalované verze", "Předch", "Další", "Překlady"},

	{"Vita Čítačka Biblie", "Hľadať v Biblii...", "VERŠ DŇA", "RÝCHLE KARTY", "Sprievodca Čítaním", "Záložky", "Poznámky", "Zvýraznenia", "uložené", "Pokračovať v čítaní", "Prehliadať Knihy", "Porovnanie", "Importovať", "Nastavenia", "Ukončiť", "Otvoriť", "Čítať", "Hľadať", "Tmavý Režim", "Svetlý Režim", "Späť", "Domov", "Zavrieť", "Zrušiť", "Vyp", "Zap", "Nastavenia Čítania", "Rozloženie", "Veľkosť textu", "Tučné písmo", "Motív", "Prepnúť Preklad", "Verzia 1", "Verzia 2", "Jazyk Aplikácie", "Aktualizovať", "Zatiaľ nedostupné", "Online aktualizácie zatiaľ nie sú dostupné.", "Nainštalované verzie", "Predch", "Ďalšia", "Preklady"},

	{"Vita Čitač Biblije", "Pretraži Bibliju...", "STIH DANA", "BRZE KARTICE", "Vodič za Čitanje", "Oznake", "Bilješke", "Isticanja", "spremljeno", "Nastavi Čitati", "Pregledaj Knjige", "Usporedba", "Uvezi", "Postavke", "Izlaz", "Otvori", "Čitaj", "Traži", "Tamni Način", "Svijetli Način", "Natrag", "Početna", "Zatvori", "Odustani", "Isklj", "Uklj", "Postavke Čitanja", "Raspored", "Veličina teksta", "Podebljano", "Tema", "Promijeni Prijevod", "Verzija 1", "Verzija 2", "Jezik Aplikacije", "Ažuriraj", "Još nije dostupno", "Online ažuriranja još nisu dostupna.", "Instalirane verzije", "Preth", "Sljed", "Prijevodi"},

	{"Vita Čitač Biblije", "Pretraži Bibliju...", "STIH DANA", "BRZE KARTICE", "Vodič za Čitanje", "Obeleživači", "Beleške", "Isticanja", "sačuvano", "Nastavi Čitanje", "Pregledaj Knjige", "Poređenje", "Uvezi", "Podešavanja", "Izlaz", "Otvori", "Čitaj", "Traži", "Tamni Režim", "Svetli Režim", "Nazad", "Početna", "Zatvori", "Otkaži", "Isklj", "Uklj", "Podešavanja Čitanja", "Raspored", "Veličina teksta", "Podebljano", "Tema", "Promeni Prevod", "Verzija 1", "Verzija 2", "Jezik Aplikacije", "Ažuriraj", "Još nije dostupno", "Online ažuriranja još nisu dostupna.", "Instalirane verzije", "Preth", "Sled", "Prevodi"},

	{"Vita Bralnik Biblije", "Išči v Bibliji...", "VERZ DNEVA", "HITRE KARTICE", "Vodnik za Branje", "Zaznamki", "Opombe", "Oznake", "shranjeno", "Nadaljuj Branje", "Brskaj Knjige", "Primerjava", "Uvozi", "Nastavitve", "Izhod", "Odpri", "Beri", "Išči", "Temni Način", "Svetli Način", "Nazaj", "Domov", "Zapri", "Prekliči", "Izkl", "Vkl", "Nastavitve Branja", "Postavitev", "Velikost besedila", "Krepko", "Tema", "Zamenjaj Prevod", "Različica 1", "Različica 2", "Jezik Aplikacije", "Posodobi", "Še ni na voljo", "Spletne posodobitve še niso na voljo.", "Nameščene različice", "Prej", "Nasl", "Prevodi"},

	{"Vita Bibelläsare", "Sök i Bibeln...", "DAGENS VERS", "SNABBKORT", "Läsguide", "Bokmärken", "Anteckningar", "Markeringar", "sparade", "Fortsätt Läsa", "Bläddra Böcker", "Jämförläge", "Importera", "Inställningar", "Avsluta", "Öppna", "Läs", "Sök", "Mörkt Läge", "Ljust Läge", "Tillbaka", "Hem", "Stäng", "Avbryt", "Av", "På", "Läsinställningar", "Layout", "Textstorlek", "Fet stil", "Tema", "Byt Översättning", "Version 1", "Version 2", "App-språk", "Uppdatera", "Inte tillgängligt än", "Onlineuppdateringar är inte tillgängliga än.", "Installerade versioner", "Föreg", "Nästa", "Versioner"},

	{"Vita Bibelleser", "Søk i Bibelen...", "DAGENS VERS", "HURTIGKORT", "Leseguide", "Bokmerker", "Notater", "Uthevinger", "lagret", "Fortsett å Lese", "Bla i Bøker", "Sammenlign", "Importer", "Innstillinger", "Avslutt", "Åpne", "Les", "Søk", "Mørk Modus", "Lys Modus", "Tilbake", "Hjem", "Lukk", "Avbryt", "Av", "På", "Leseinnstillinger", "Oppsett", "Tekststørrelse", "Fet tekst", "Tema", "Bytt Versjon", "Versjon 1", "Versjon 2", "App-språk", "Oppdater", "Ikke tilgjengelig ennå", "Nettoppdateringer er ikke tilgjengelige ennå.", "Installerte versjoner", "Forr", "Neste", "Versjoner"},

	{"Vita Bibellæser", "Søg i Bibelen...", "DAGENS VERS", "HURTIGKORT", "Læseguide", "Bogmærker", "Noter", "Fremhævninger", "gemt", "Fortsæt Læsning", "Gennemse Bøger", "Sammenlign", "Import", "Indstillinger", "Afslut", "Åbn", "Læs", "Søg", "Mørk Tilstand", "Lys Tilstand", "Tilbage", "Hjem", "Luk", "Annuller", "Fra", "Til", "Læseindstillinger", "Layout", "Tekststørrelse", "Fed skrift", "Tema", "Skift Version", "Version 1", "Version 2", "App-sprog", "Opdater", "Ikke tilgængelig endnu", "Onlineopdateringer er ikke tilgængelige endnu.", "Installerede versioner", "Forr", "Næste", "Versioner"},

	{"Vita Raamattulukija", "Etsi Raamatusta...", "PÄIVÄN JAE", "PIKAKORTIT", "Lukuopas", "Kirjanmerkit", "Muistiinpanot", "Korostukset", "tallennettu", "Jatka Lukemista", "Selaa Kirjoja", "Vertailutila", "Tuo", "Asetukset", "Poistu", "Avaa", "Lue", "Hae", "Tumma Tila", "Vaalea Tila", "Takaisin", "Koti", "Sulje", "Peruuta", "Pois", "Päällä", "Lukuasetukset", "Asettelu", "Tekstin koko", "Lihavoitu", "Teema", "Vaihda Käännös", "Versio 1", "Versio 2", "Sovelluksen Kieli", "Päivitä", "Ei vielä saatavilla", "Verkkopäivitykset eivät ole vielä saatavilla.", "Asennetut käännökset", "Edell", "Seur", "Käännökset"},

	{"Vita Bībeles Lasītājs", "Meklēt Bībelē...", "DIENAS PANTS", "ĀTRĀS KARTES", "Lasīšanas Ceļvedis", "Grāmatzīmes", "Piezīmes", "Izcēlumi", "saglabāti", "Turpināt Lasīt", "Pārlūkot Grāmatas", "Salīdzināšana", "Importēt", "Iestatījumi", "Iziet", "Atvērt", "Lasīt", "Meklēt", "Tumšais Režīms", "Gaišais Režīms", "Atpakaļ", "Sākums", "Aizvērt", "Atcelt", "Izsl", "Iesl", "Lasīšanas Iestatījumi", "Izkārtojums", "Teksta izmērs", "Treknraksts", "Tēma", "Mainīt Tulkojumu", "Versija 1", "Versija 2", "Lietotnes Valoda", "Atjaunināt", "Vēl nav pieejams", "Tiešsaistes atjauninājumi vēl nav pieejami.", "Instalētās versijas", "Iepr", "Nāk", "Versijas"},

	{"Vita Biblijos Skaityklė", "Ieškoti Biblijoje...", "DIENOS EILUTĖ", "GREITOS KORTELĖS", "Skaitymo Vadovas", "Žymės", "Pastabos", "Paryškinimai", "išsaugota", "Tęsti Skaitymą", "Naršyti Knygas", "Palyginimas", "Importuoti", "Nustatymai", "Išeiti", "Atidaryti", "Skaityti", "Ieškoti", "Tamsus Režimas", "Šviesus Režimas", "Atgal", "Pradžia", "Uždaryti", "Atšaukti", "Išj", "Įj", "Skaitymo Nustatymai", "Išdėstymas", "Teksto dydis", "Paryškintas", "Tema", "Keisti Vertimą", "Versija 1", "Versija 2", "Programos Kalba", "Atnaujinti", "Dar nepasiekiama", "Internetiniai atnaujinimai dar nepasiekiami.", "Įdiegtos versijos", "Ankst", "Kitas", "Versijos"},

	{"Vita Piiblilugeja", "Otsi Piiblist...", "PÄEVA SALM", "KIIRKAARDID", "Lugemisjuhend", "Järjehoidjad", "Märkmed", "Esiletõstmised", "salvestatud", "Jätka Lugemist", "Sirvi Raamatuid", "Võrdlusrežiim", "Impordi", "Seaded", "Välju", "Ava", "Loe", "Otsi", "Tume Režiim", "Hele Režiim", "Tagasi", "Avaleht", "Sulge", "Tühista", "Väljas", "Sees", "Lugemisseaded", "Paigutus", "Teksti suurus", "Paks kiri", "Teema", "Vaheta Tõlget", "Versioon 1", "Versioon 2", "Rakenduse Keel", "Uuenda", "Pole veel saadaval", "Veebiuuendused pole veel saadaval.", "Paigaldatud versioonid", "Eelm", "Järgm", "Versioonid"},

	{"Vita Lector Bíblic", "Cerca a la Bíblia...", "VERSET DEL DIA", "TARGETES RÀPIDES", "Guia de Lectura", "Marcadors", "Notes", "Ressaltats", "desats", "Continua Llegint", "Explora Llibres", "Mode Comparar", "Importa", "Configuració", "Surt", "Obre", "Llegeix", "Cerca", "Mode Fosc", "Mode Clar", "Enrere", "Inici", "Tanca", "Cancel·la", "No", "Sí", "Ajustos de Lectura", "Disseny", "Mida del text", "Negreta", "Tema", "Canvia Versió", "Versió 1", "Versió 2", "Idioma de l'App", "Actualitza", "Encara no disponible", "Les actualitzacions encara no estan disponibles.", "Versions instal·lades", "Ant", "Seg", "Versions"},

	{"Vita Библия", "Поиск по Библии...", "СТИХ ДНЯ", "БЫСТРЫЕ КАРТЫ", "Путеводитель", "Закладки", "Заметки", "Выделения", "сохранено", "Продолжить чтение", "Книги Библии", "Сравнение", "Импорт", "Настройки", "Выход", "Открыть", "Читать", "Поиск", "Тёмная тема", "Светлая тема", "Назад", "Главная", "Закрыть", "Отмена", "Выкл", "Вкл", "Настройки чтения", "Режим", "Размер шрифта", "Жирный шрифт", "Тема", "Сменить перевод", "Перевод 1", "Перевод 2", "Язык приложения", "Обновление", "Пока недоступно", "Онлайн-обновления пока недоступны.", "Установленные переводы", "Пред", "След", "Переводы"},

	{"Vita Біблія", "Пошук у Біблії...", "ВІРШ ДНЯ", "ШВИДКІ КАРТКИ", "Путівник Читання", "Закладки", "Нотатки", "Виділення", "збережено", "Продовжити читання", "Книги Біблії", "Порівняння", "Імпорт", "Налаштування", "Вихід", "Відкрити", "Читати", "Пошук", "Темна тема", "Світла тема", "Назад", "Головна", "Закрити", "Скасувати", "Вимк", "Увімк", "Налаштування читання", "Макет", "Розмір тексту", "Жирний шрифт", "Тема", "Змінити переклад", "Переклад 1", "Переклад 2", "Мова додатку", "Оновлення", "Поки недоступно", "Онлайн-оновлення поки недоступні.", "Встановлені переклади", "Попер", "Наст", "Переклади"},

	{"Vita Библия", "Търсене в Библията...", "СТИХ НА ДЕНЯ", "БЪРЗИ КАРТИ", "Наръчник за Четене", "Отметки", "Бележки", "Маркировки", "запазени", "Продължи четенето", "Книги", "Сравнение", "Импортирай", "Настройки", "Изход", "Отвори", "Чети", "Търси", "Тъмен режим", "Светъл режим", "Назад", "Начало", "Затвори", "Отказ", "Изкл", "Вкл", "Настройки за четене", "Оформление", "Размер на текст", "Удебелен", "Тема", "Смяна на превод", "Версия 1", "Версия 2", "Език на прилож.", "Актуализация", "Все още недостъпно", "Онлайн актуализациите все още не са достъпни.", "Инсталирани версии", "Предишна", "Следваща", "Преводи"},

	{"Vita Kutsal Kitap", "Kutsal Kitap'ta ara...", "GÜNÜN AYETİ", "HIZLI KARTLAR", "Okuma Rehberi", "Yer İmleri", "Notlar", "Vurgular", "kayıtlı", "Okumaya Devam Et", "Kitaplara Göz At", "Karşılaştırma", "İçe Aktar", "Ayarlar", "Çıkış", "Aç", "Oku", "Ara", "Karanlık Mod", "Aydınlık Mod", "Geri", "Ana Sayfa", "Kapat", "İptal", "Kapalı", "Açık", "Okuma Ayarları", "Düzen", "Metin boyutu", "Kalın metin", "Tema", "Sürüm Değiştir", "Sürüm 1", "Sürüm 2", "Uygulama Dili", "Güncelle", "Henüz mevcut değil", "Çevrimiçi güncellemeler henüz mevcut değil.", "Yüklü sürümler", "Önceki", "Sonraki", "Sürümler"},

	{"Vita Bible Reader", "Maghanap sa Bibliya...", "TALATA NG ARAW", "MABILISANG KARD", "Gabay sa Pagbasa", "Mga Bookmark", "Mga Tala", "Mga Highlight", "naka-save", "Magpatuloy sa Pagbasa", "Mga Aklat", "Paghahambing", "Mag-import", "Mga Setting", "Lumabas", "Buksan", "Basahin", "Hanapin", "Dark Mode", "Light Mode", "Bumalik", "Home", "Isara", "Kanselahin", "Off", "On", "Mga Setting sa Pagbasa", "Layout", "Laki ng teksto", "Makapal na letra", "Tema", "Palitan ang Bersyon", "Bersyon 1", "Bersyon 2", "Wika ng App", "Update", "Hindi pa magagamit", "Hindi pa magagamit ang update sa ngayon.", "Mga naka-install na bersyon", "Nakaraan", "Susunod", "Mga Bersyon"},

	{"Vita Bible Reader", "Pangita sa Bibliya...", "BERSIKULO KARON", "DALI NGA KARD", "Giya sa Pagbasa", "Mga Bookmark", "Mga Nota", "Mga Highlight", "na-save", "Padayon sa Pagbasa", "Mga Basahon", "Pagtandi", "Pag-import", "Mga Setting", "Gawas", "Ablihi", "Basaha", "Pangita", "Dark Mode", "Light Mode", "Balik", "Home", "Sirad-i", "Kanselahon", "Off", "On", "Mga Setting sa Pagbasa", "Layout", "Gidak-on sa teksto", "Baga nga letra", "Tema", "Ilisi ang Bersyon", "Bersyon 1", "Bersyon 2", "Pinulongan sa App", "Update", "Wala pa magamit", "Wala pa magamit ang update karon.", "Mga na-install nga bersyon", "Miagi", "Sunod", "Mga Bersyon"},

	{"Vita Bible Reader", "Mangita sa Biblia...", "BERSIKULO SUBONG", "MADASIG NGA KARD", "Giya sa Pagbasa", "Mga Bookmark", "Mga Tala", "Mga Highlight", "na-save", "Padayon sa Pagbasa", "Mga Libro", "Pagpaanggid", "Mag-import", "Mga Setting", "Gwa", "Buksan", "Basahon", "Mangita", "Dark Mode", "Light Mode", "Balik", "Home", "Sirad-i", "Kanselahon", "Off", "On", "Mga Setting sa Pagbasa", "Layout", "Kadakuon sang teksto", "Madamol nga letra", "Tema", "Ilisan ang Bersyon", "Bersyon 1", "Bersyon 2", "Linggwahe sang App", "Update", "Wala pa magamit", "Wala pa magamit ang update subong.", "Mga naka-install nga bersyon", "Nagligad", "Masunod", "Mga Bersyon"},

	{"Vita Bible Reader", "Agsapul iti Biblia...", "BERSIKULO ITA", "NAPARDAS A KARD", "Giya ti Panagbasa", "Dagiti Bookmark", "Dagiti Nota", "Dagiti Highlight", "naidulin", "Ituloy nga Agbasa", "Dagiti Libro", "Panagidasig", "Ag-import", "Dagiti Setting", "Rummuar", "Lukatan", "Basaen", "Agsapul", "Dark Mode", "Light Mode", "Agsubli", "Home", "Irikep", "Kanselaren", "Off", "On", "Setting ti Panagbasa", "Layout", "Kadakkel ti teksto", "Napuskul a letra", "Tema", "Sukatan ti Bersion", "Bersion 1", "Bersion 2", "Pagsasao ti App", "Update", "Awan pay", "Awan pay ti online update ita.", "Dagiti naka-install a bersion", "Napalabas", "Sumaruno", "Dagiti Bersion"},

	{"Vita Bible Reader", "Pamiling ha Biblia...", "BERSIKULO YANA", "MADAGMIT NGA KARD", "Giya ha Pagbasa", "Mga Bookmark", "Mga Tala", "Mga Highlight", "nahipatik", "Padayon ha Pagbasa", "Mga Basahon", "Pagtanding", "Pag-import", "Mga Setting", "Gawas", "Abrihi", "Basaha", "Pamiling", "Dark Mode", "Light Mode", "Balik", "Home", "Sirad-i", "Kanselahon", "Off", "On", "Mga Setting ha Pagbasa", "Layout", "Kadako han teksto", "Madakmol nga letra", "Tema", "Ilisi an Bersyon", "Bersyon 1", "Bersyon 2", "Yinaknan han App", "Update", "Waray pa", "Waray pa online update yana.", "Mga naka-install nga bersyon", "Naglabay", "Sunod", "Mga Bersyon"},

	{"Vita Pembaca Alkitab", "Cari di Alkitab...", "AYAT HARI INI", "KARTU CEPAT", "Panduan Baca", "Penanda", "Catatan", "Sorotan", "tersimpan", "Lanjutkan Membaca", "Jelajahi Kitab", "Mode Banding", "Impor", "Pengaturan", "Keluar", "Buka", "Baca", "Cari", "Mode Gelap", "Mode Terang", "Kembali", "Beranda", "Tutup", "Batal", "Mati", "Aktif", "Pengaturan Baca", "Tata letak", "Ukuran teks", "Teks tebal", "Tema", "Ganti Versi", "Versi 1", "Versi 2", "Bahasa Aplikasi", "Perbarui", "Belum tersedia", "Pembaruan online belum tersedia.", "Versi terpasang", "Sblm", "Lanjut", "Versi"},

	{"Vita Pembaca Alkitab", "Cari dalam Alkitab...", "AYAT HARI INI", "KAD PANTAS", "Panduan Bacaan", "Penanda Buku", "Nota", "Sorotan", "disimpan", "Sambung Membaca", "Semak Kitab", "Mod Banding", "Import", "Tetapan", "Keluar", "Buka", "Baca", "Cari", "Mod Gelap", "Mod Cerah", "Kembali", "Utama", "Tutup", "Batal", "Mati", "Hidup", "Tetapan Bacaan", "Susun atur", "Saiz teks", "Teks tebal", "Tema", "Tukar Versi", "Versi 1", "Versi 2", "Bahasa Aplikasi", "Kemas Kini", "Belum tersedia", "Kemas kini dalam talian belum tersedia.", "Versi dipasang", "Sblm", "Seterus", "Versi"},

	{"Vita Đọc Kinh Thánh", "Tìm trong Kinh Thánh...", "CÂU GỐC HÔM NAY", "THẺ NHANH", "Hướng Dẫn Đọc", "Đánh Dấu", "Ghi Chú", "Tô Sáng", "đã lưu", "Đọc Tiếp", "Duyệt Sách", "Chế Độ So Sánh", "Nhập", "Cài Đặt", "Thoát", "Mở", "Đọc", "Tìm", "Chế Độ Tối", "Chế Độ Sáng", "Quay Lại", "Trang Chủ", "Đóng", "Hủy", "Tắt", "Bật", "Cài Đặt Đọc", "Bố cục", "Cỡ chữ", "Chữ đậm", "Chủ đề", "Đổi Bản Dịch", "Bản 1", "Bản 2", "Ngôn Ngữ Ứng Dụng", "Cập Nhật", "Chưa khả dụng", "Cập nhật trực tuyến chưa khả dụng.", "Bản đã cài đặt", "Trước", "Sau", "Bản Dịch"},

	{"Vita Msomaji Biblia", "Tafuta katika Biblia...", "AYA YA LEO", "KADI ZA HARAKA", "Mwongozo wa Kusoma", "Alamisho", "Maelezo", "Vivutio", "zimehifadhiwa", "Endelea Kusoma", "Vinjari Vitabu", "Linganisha", "Ingiza", "Mipangilio", "Toka", "Fungua", "Soma", "Tafuta", "Hali ya Giza", "Hali ya Mwanga", "Rudi", "Nyumbani", "Funga", "Ghairi", "Zima", "Washa", "Mipangilio ya Kusoma", "Mpangilio", "Ukubwa wa maandishi", "Maandishi mazito", "Mandhari", "Badilisha Toleo", "Toleo 1", "Toleo 2", "Lugha ya Programu", "Sasisha", "Haipatikani bado", "Masasisho bado hayapatikani.", "Matoleo yaliyopakuliwa", "Iliyopita", "Inayofuata", "Matoleo"},

	{"Vita Bybelleser", "Soek in die Bybel...", "VERS VAN DIE DAG", "VINNIGE KAARTE", "Leesgids", "Boekmerke", "Notas", "Hoogtepunte", "gestoor", "Lees Verder", "Blaai deur Boeke", "Vergelykmodus", "Voer in", "Instellings", "Verlaat", "Open", "Lees", "Soek", "Donker Modus", "Lig Modus", "Terug", "Tuis", "Sluit", "Kanselleer", "Af", "Aan", "Leesinstellings", "Uitleg", "Teksgrootte", "Vetdruk", "Tema", "Wissel Weergawe", "Weergawe 1", "Weergawe 2", "App-taal", "Dateer op", "Nog nie beskikbaar", "Aanlyn opdaterings is nog nie beskikbaar nie.", "Geïnstalleerde weergawes", "Vorige", "Volgende", "Weergawes"},

	{"Vita Oluka Bibeli", "Wa ninu Bibeli...", "ESE TI ONI", "AWON KAADI", "Itọsọna Kika", "Ami-iwe", "Akosile", "Ifami-si", "ti fipamo", "Tesiwaju Kika", "Wo Awon Iwe", "Ifiwewe", "Import", "Eto", "Jade", "Si", "Ka", "Wa", "Ipo Dudu", "Ipo Imole", "Pada", "Ile", "Ti", "Fagile", "Pa", "Tan", "Eto Kika", "Ifilele", "Iwon oro", "Oro nipon", "Akori", "Yi Eda Pada", "Eda 1", "Eda 2", "Ede App", "Imudojuiwon", "Ko tii si", "Imudojuiwon ori ayelujara ko tii si.", "Awon eda ti o wa", "Teleri", "Tokan", "Awon Eda"},

	{"Vita Ogu Baibul", "Choo na Baibul...", "AMAOKWU TAA", "KAADI NGWA", "Ntuziaka Ọgụgụ", "Ihe Nribama", "Ndetu", "Ihe Ngosi", "echekwa", "Gaa n'ihu", "Choo Akwukwo", "Ntule", "Import", "Ntoala", "Puo", "Mepee", "Guo", "Choo", "Onodu Ojii", "Onodu Ihe", "Azu", "Ulo", "Mechie", "Kagbuo", "Gbanyuo", "Gbanye", "Ntoala Ogugu", "Nhazi", "Ogo ederede", "Ederede siri ike", "Isiokwu", "Gbanwee Ntughari", "Ntughari 1", "Ntughari 2", "Asusu App", "Mmelite", "O dighi ugbu a", "Mmelite n'intanet adighi ugbu a.", "Ntughari di", "Gara aga", "Ozo", "Ntughari"},

	{"Vita Umfundi weBhayibheli", "Sesha eBhayibhelini...", "IVESI LANAMUHLA", "AMAKHADI ASHESHAYO", "Umhlahlandlela", "Izimpawu", "Amanothi", "Okugqanyisiwe", "kulondoloziwe", "Qhubeka Ufunda", "Phequlula Izincwadi", "Ukuqhathanisa", "Import", "Izilungiselelo", "Phuma", "Vula", "Funda", "Sesha", "Imodi Emnyama", "Imodi Ekhanyayo", "Emuva", "Ekhaya", "Vala", "Khansela", "Valiwe", "Vuliwe", "Izilungiselelo Zokufunda", "Isakhiwo", "Usayizi wombhalo", "Umbhalo ogqamile", "Itimu", "Shintsha Inguqulo", "Inguqulo 1", "Inguqulo 2", "Ulimi Lohlelo", "Buyekeza", "Akukatholakali", "Izibuyekezo azikatholakali okwamanje.", "Izinguqulo ezifakiwe", "Okwedlule", "Okulandelayo", "Izinguqulo"},

	{"Vita Muverengi weBhaibheri", "Tsvaga muBhaibheri...", "VHESI RANHASI", "MAKADHI", "Gwaro reKuverenga", "Zviratidzo", "Zvinyorwa", "Zvakaratidzwa", "zvakachengetwa", "Ramba Uchiverenga", "Ongorora Mabhuku", "Kuenzanisa", "Import", "Zvirongwa", "Buda", "Vhura", "Verenga", "Tsvaga", "Rima", "Chiedza", "Dzoka", "Kumba", "Vhara", "Kanzura", "Kudzima", "Kubatidza", "Zvirongwa zveKuverenga", "Marongero", "Saizi yemavara", "Mavara makobvu", "Ruvara", "Chinja Shanduro", "Shanduro 1", "Shanduro 2", "Mutauro weApp", "Vandudza", "Hazvisati zvavapo", "Kuvandudza hakusati kwavapo.", "Shanduro dziripo", "Yapfuura", "Inotevera", "Shanduro"},

	{"Vita Powerenga Baibulo", "Fufuzani m'Baibulo...", "VESI LA LERO", "MAKADI", "Kalozera", "Zizindikiro", "Zolemba", "Zowunikira", "zosungidwa", "Pitirizani Kuwerenga", "Sankhani Mabuku", "Kuyerekeza", "Import", "Zokonda", "Tulukani", "Tsegulani", "Werengani", "Fufuzani", "Mdima", "Kuwala", "Bwererani", "Kunyumba", "Tsekani", "Letsani", "Zimitsa", "Yatsa", "Zokonda Powerenga", "Masanjidwe", "Kukula kwa mawu", "Mawu okhuthala", "Mtundu", "Sinthani Baibulo", "Baibulo 1", "Baibulo 2", "Chilankhulo", "Sinthani", "Sichinapezeke", "Zosintha sizinapezeke pano.", "Mabaibulo omwe alipo", "Yam'mbuyo", "Yotsatira", "Mabaibulo"},

	{"Vita Mpamaky Baiboly", "Karohy ao amin'ny Baiboly...", "ANDININY ANIO", "KARATRA HAINGANA", "Torolalana", "Marika", "Naoty", "Fanasongadinana", "voatahiry", "Tohizo ny Famakiana", "Hijery Boky", "Fampitahana", "Import", "Fikirakirana", "Hivoaka", "Sokafy", "Vakio", "Karohy", "Maizina", "Mazava", "Hiverina", "Fandraisana", "Hidio", "Ajanony", "Maty", "Velona", "Fikirakirana Famakiana", "Endrika", "Haben'ny soratra", "Soratra matevina", "Loko", "Hanova Dikan-teny", "Dikan-teny 1", "Dikan-teny 2", "Fitenin'ny App", "Fanavaozana", "Tsy mbola misy", "Tsy mbola misy ny fanavaozana.", "Dikan-teny misy", "Teo aloha", "Manaraka", "Dikan-teny"},

	{"Vita Lektè Bib", "Chèche nan Bib la...", "VÈSÈ JOU A", "KAT RAPID", "Gid Lekti", "Makè", "Nòt", "Souliye", "sove", "Kontinye Li", "Chwazi Liv", "Konpare", "Import", "Paramèt", "Sòti", "Louvri", "Li", "Chèche", "Mòd Nwa", "Mòd Klè", "Retounen", "Akèy", "Fèmen", "Anile", "Fèmen", "Louvri", "Paramèt Lekti", "Dispozisyon", "Gwosè tèks", "Tèks gra", "Tèm", "Chanje Vèsyon", "Vèsyon 1", "Vèsyon 2", "Lang Aplikasyon", "Mizajou", "Poko disponib", "Mizajou sou entènèt poko disponib.", "Vèsyon enstale", "Anvan", "Apre", "Vèsyon yo"}
};
static const char *tr(int id)
{
	int l = (g_appLang < 0 || g_appLang >= N_APP_LANGS) ? 0 : g_appLang;
	if (id < 0 || id >= T_COUNT) return "";
	return UI_STR[l][id];
}

// ---- Themes
#define NTHEMES 5
static const char *THEME_NAMES[NTHEMES] = {"Sage", "Ocean", "Purple", "Sepia", "Teal"};
typedef struct { unsigned int bg, fg, dim, sel, acc, card, border, surf, pill, pri; } MTheme;
static const MTheme M_LIGHT[NTHEMES] = {
	{RGBA8(0xEA,0xF0,0xED,255), RGBA8(0x25,0x30,0x2D,255), RGBA8(0x64,0x74,0x6F,255), RGBA8(0xDC,0xEC,0xE5,255), RGBA8(0x6E,0xA1,0x91,255), RGBA8(0xFF,0xFF,0xFF,255), RGBA8(0xD2,0xE0,0xDA,255), RGBA8(0xF6,0xFA,0xF8,255), RGBA8(0xD8,0xE4,0xDF,255), RGBA8(0xCE,0xE4,0xDB,255)},
	{RGBA8(0xE8,0xF0,0xFA,255), RGBA8(0x22,0x2E,0x42,255), RGBA8(0x62,0x71,0x88,255), RGBA8(0xDC,0xE8,0xFC,255), RGBA8(0x66,0x96,0xDC,255), RGBA8(0xFF,0xFF,0xFF,255), RGBA8(0xCF,0xDC,0xEE,255), RGBA8(0xF6,0xF9,0xFE,255), RGBA8(0xD6,0xE3,0xF4,255), RGBA8(0xCC,0xDF,0xFA,255)},
	{RGBA8(0xF0,0xEB,0xF8,255), RGBA8(0x2D,0x26,0x3E,255), RGBA8(0x70,0x68,0x84,255), RGBA8(0xEA,0xE1,0xFC,255), RGBA8(0x96,0x7D,0xCC,255), RGBA8(0xFF,0xFF,0xFF,255), RGBA8(0xDC,0xD4,0xEC,255), RGBA8(0xF9,0xF7,0xFD,255), RGBA8(0xE1,0xD9,0xF0,255), RGBA8(0xDE,0xD3,0xFA,255)},
	{RGBA8(0xF3,0xEB,0xE1,255), RGBA8(0x36,0x2B,0x22,255), RGBA8(0x7C,0x6D,0x60,255), RGBA8(0xF6,0xE7,0xD6,255), RGBA8(0xC2,0x8E,0x5E,255), RGBA8(0xFF,0xFF,0xFF,255), RGBA8(0xE2,0xD5,0xC6,255), RGBA8(0xFB,0xF8,0xF4,255), RGBA8(0xE6,0xDA,0xCC,255), RGBA8(0xEF,0xDC,0xC6,255)},
	{RGBA8(0xE6,0xF2,0xF2,255), RGBA8(0x1E,0x33,0x34,255), RGBA8(0x5C,0x74,0x76,255), RGBA8(0xD6,0xEE,0xEE,255), RGBA8(0x52,0xA6,0xA6,255), RGBA8(0xFF,0xFF,0xFF,255), RGBA8(0xCA,0xDF,0xDF,255), RGBA8(0xF5,0xFB,0xFB,255), RGBA8(0xD2,0xE5,0xE5,255), RGBA8(0xC6,0xE6,0xE6,255)}
};
static const MTheme M_DARK[NTHEMES] = {
	{RGBA8(0x23,0x29,0x27,255), RGBA8(0xEE,0xF2,0xF0,255), RGBA8(0x9E,0xAE,0xA8,255), RGBA8(0x2C,0x42,0x3B,255), RGBA8(0x8D,0xC4,0xB3,255), RGBA8(0x16,0x1B,0x19,255), RGBA8(0x35,0x42,0x3E,255), RGBA8(0x2B,0x34,0x31,255), RGBA8(0x36,0x42,0x3E,255), RGBA8(0x2C,0x3E,0x38,255)},
	{RGBA8(0x1F,0x25,0x31,255), RGBA8(0xEC,0xF1,0xF9,255), RGBA8(0x9B,0xAA,0xC0,255), RGBA8(0x26,0x3D,0x62,255), RGBA8(0x8C,0xB8,0xFA,255), RGBA8(0x14,0x19,0x23,255), RGBA8(0x32,0x3D,0x50,255), RGBA8(0x26,0x2F,0x40,255), RGBA8(0x32,0x3E,0x52,255), RGBA8(0x25,0x37,0x54,255)},
	{RGBA8(0x25,0x20,0x30,255), RGBA8(0xF0,0xEC,0xF8,255), RGBA8(0xAE,0xA4,0xC2,255), RGBA8(0x3F,0x31,0x64,255), RGBA8(0xC6,0xB0,0xFA,255), RGBA8(0x18,0x15,0x21,255), RGBA8(0x3C,0x35,0x4D,255), RGBA8(0x2E,0x28,0x3C,255), RGBA8(0x3B,0x34,0x4D,255), RGBA8(0x37,0x2C,0x52,255)},
	{RGBA8(0x29,0x23,0x1D,255), RGBA8(0xF2,0xEB,0xE3,255), RGBA8(0xBA,0xAC,0x9E,255), RGBA8(0x4E,0x3A,0x24,255), RGBA8(0xEC,0xC0,0x92,255), RGBA8(0x1B,0x16,0x12,255), RGBA8(0x44,0x3A,0x30,255), RGBA8(0x33,0x2B,0x23,255), RGBA8(0x42,0x38,0x2E,255), RGBA8(0x40,0x32,0x24,255)},
	{RGBA8(0x1D,0x29,0x2A,255), RGBA8(0xE8,0xF4,0xF4,255), RGBA8(0x98,0xB2,0xB4,255), RGBA8(0x1F,0x44,0x46,255), RGBA8(0x80,0xD6,0xD6,255), RGBA8(0x12,0x1B,0x1C,255), RGBA8(0x2E,0x41,0x43,255), RGBA8(0x24,0x33,0x35,255), RGBA8(0x2E,0x42,0x44,255), RGBA8(0x1F,0x3D,0x3F,255)}
};
static const MTheme *mt(void) { int i = g_theme < 0 || g_theme >= NTHEMES ? 0 : g_theme; return g_night ? &M_DARK[i] : &M_LIGHT[i]; }
static unsigned int col_bg(void) { return mt()->bg; }
static unsigned int col_fg(void) { return mt()->fg; }
static unsigned int col_dim(void) { return mt()->dim; }
static unsigned int col_sel(void) { return mt()->sel; }
static unsigned int col_acc(void) { return mt()->acc; }
static unsigned int col_card(void) { return mt()->card; }
static unsigned int col_border(void) { return mt()->border; }
static unsigned int col_surf(void) { return mt()->surf; }
static unsigned int col_pill(void) { return mt()->pill; }
static unsigned int col_pri(void) { return mt()->pri; }
static unsigned int col_on_pri(void) { return col_fg(); }
static unsigned int col_on_pri_sub(void) { return col_dim(); }
static unsigned int col_on_acc(void) { return g_night ? col_card() : 0xFFFFFFFF; }
static unsigned int col_on_pri_acc(void) { return col_acc(); }
static unsigned int col_crease(void) { unsigned int c = mt()->card; return RGBA8(((c & 0xFF) * 7) / 10, (((c >> 8) & 0xFF) * 7) / 10, (((c >> 16) & 0xFF) * 7) / 10, 255); }
static unsigned int col_cmp_alt(void) { return col_acc(); }

static void rrect(int x, int y, int w, int h, int r, unsigned int c)
{
	if (w <= 0 || h <= 0) return;
	if (r * 2 > h) r = h / 2;
	if (r * 2 > w) r = w / 2;
	if (r <= 0) { vita2d_draw_rectangle(x, y, w, h, c); return; }
	float fr = (r >= h / 2) ? (h * 0.5f) : (float)r;
	for (int i = 0; i < r; i++) {
		float dy = fr - ((float)i + 0.5f);
		if (dy < 0.0f) dy = 0.0f;
		float dx = sqrtf(fr * fr - dy * dy);
		int inset = (int)floorf(fr - dx + 0.5f);
		if (inset < 0) inset = 0;
		if (inset * 2 >= w) continue;
		vita2d_draw_rectangle(x + inset, y + i, w - 2 * inset, 1, c);
		vita2d_draw_rectangle(x + inset, y + h - 1 - i, w - 2 * inset, 1, c);
	}
	if (h > 2 * r) vita2d_draw_rectangle(x, y + r, w, h - 2 * r, c);
}
static void rrect_shadow(int x, int y, int w, int h, int r)
{
	unsigned int s1 = g_night ? RGBA8(0, 0, 0, 32) : RGBA8(0, 0, 0, 9);
	unsigned int s2 = g_night ? RGBA8(0, 0, 0, 14) : RGBA8(0, 0, 0, 4);
	rrect(x, y + 2, w, h, r, s1);
	rrect(x, y + 4, w, h, r, s2);
}
static void rrect_outline(int x, int y, int w, int h, int r, unsigned int border, unsigned int fill)
{
	if (r >= 10) rrect_shadow(x, y, w, h, r);
	if (border) {
		rrect(x, y, w, h, r, border);
		rrect(x + 1, y + 1, w - 2, h - 2, r > 1 ? r - 1 : r, fill);
	} else {
		rrect(x, y, w, h, r, fill);
	}
}
static void rrect_border2(int x, int y, int w, int h, int r, unsigned int border, unsigned int fill)
{
	rrect(x, y, w, h, r, border);
	rrect(x + 2, y + 2, w - 4, h - 4, r > 2 ? r - 2 : r, fill);
}

static void sysfont_init(void);
static void sysfont_fini(void);

static void begin_frame(void)
{
	if (g_sysResetPending && !g_animActive && fabsf(g_dragX) <= 1.0f) {
		g_sysResetPending = 0;
		vita2d_wait_rendering_done();
		sysfont_fini();
		sysfont_init();
	}
	vita2d_start_drawing();
	vita2d_clear_screen();
	vita2d_draw_rectangle(0, 0, SCR_W, SCR_H, col_bg());
}
static void end_frame(void) { vita2d_end_drawing(); vita2d_swap_buffers(); }

static unsigned char *load_file_mem(const char *path, unsigned int *outLen)
{
	FILE *f = fopen(path, "rb");
	if (!f) return NULL;
	fseek(f, 0, SEEK_END);
	long sz = ftell(f);
	fseek(f, 0, SEEK_SET);
	if (sz <= 0) { fclose(f); return NULL; }
	unsigned char *buf = malloc((size_t)sz);
	if (!buf || fread(buf, 1, (size_t)sz, f) != (size_t)sz) { free(buf); fclose(f); return NULL; }
	fclose(f);
	*outLen = (unsigned int)sz;
	return buf;
}

static void font_init(void)
{
	g_ttfBuf[0] = load_file_mem("app0:data/font.ttf", &g_ttfLen[0]);
	g_ttfBuf[1] = load_file_mem("app0:data/font_bold.ttf", &g_ttfLen[1]);
	g_ttfBuf[2] = load_file_mem("app0:data/serif.ttf", &g_ttfLen[2]);
	g_ttfBuf[3] = load_file_mem("app0:data/serif_bold.ttf", &g_ttfLen[3]);
	g_ttfBuf[4] = load_file_mem("app0:data/font_italic.ttf", &g_ttfLen[4]);
	if ((g_ttfBuf[0] || g_ttfBuf[2]) && FT_Init_FreeType(&g_ftLib) == 0) {
		if (g_ttfBuf[0] && FT_New_Memory_Face(g_ftLib, g_ttfBuf[0], g_ttfLen[0], 0, &g_ftFace[0]) != 0)
			g_ftFace[0] = NULL;
		if (g_ttfBuf[2] && FT_New_Memory_Face(g_ftLib, g_ttfBuf[2], g_ttfLen[2], 0, &g_ftFace[1]) != 0)
			g_ftFace[1] = NULL;
	}
}

static void font_fini(void)
{
	for (int b = 0; b < 5; b++)
		for (int px = 0; px <= FONT_MAX_PX; px++)
			if (g_vf[b][px]) { vita2d_free_font(g_vf[b][px]); g_vf[b][px] = NULL; }
	for (int s = 0; s < N_SCRIPT_FONTS; s++) {
		for (int px = 0; px <= FONT_MAX_PX; px++)
			if (g_sfFont[s][px]) { vita2d_free_font(g_sfFont[s][px]); g_sfFont[s][px] = NULL; }
		free(g_sfBuf[s]); g_sfBuf[s] = NULL; g_sfLen[s] = 0; g_sfTried[s] = 0;
	}
	for (int i = 0; i < 2; i++)
		if (g_ftFace[i]) { FT_Done_Face(g_ftFace[i]); g_ftFace[i] = NULL; }
	if (g_ftLib) { FT_Done_FreeType(g_ftLib); g_ftLib = NULL; }
	for (int b = 0; b < 5; b++) { free(g_ttfBuf[b]); g_ttfBuf[b] = NULL; g_ttfLen[b] = 0; }
}

static int utf8_decode_one(const char *s, unsigned int *outCp)
{
	const unsigned char *p = (const unsigned char *)s;
	unsigned int c = p[0];
	if (c < 0x80) { *outCp = c; return 1; }
	if ((c & 0xE0) == 0xC0 && (p[1] & 0xC0) == 0x80) {
		*outCp = ((c & 0x1F) << 6) | (p[1] & 0x3F); return 2;
	}
	if ((c & 0xF0) == 0xE0 && (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80) {
		*outCp = ((c & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F); return 3;
	}
	if ((c & 0xF8) == 0xF0 && (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80 && (p[3] & 0xC0) == 0x80) {
		*outCp = ((c & 0x07) << 18) | ((p[1] & 0x3F) << 12) | ((p[2] & 0x3F) << 6) | (p[3] & 0x3F); return 4;
	}
	*outCp = 0xFFFD;
	return 1;
}

static int utf8_encode_one(unsigned int cp, char *out)
{
	if (cp < 0x80) { out[0] = (char)cp; return 1; }
	if (cp < 0x800) { out[0] = (char)(0xC0 | (cp >> 6)); out[1] = (char)(0x80 | (cp & 0x3F)); return 2; }
	if (cp < 0x10000) { out[0] = (char)(0xE0 | (cp >> 12)); out[1] = (char)(0x80 | ((cp >> 6) & 0x3F)); out[2] = (char)(0x80 | (cp & 0x3F)); return 3; }
	out[0] = (char)(0xF0 | (cp >> 18)); out[1] = (char)(0x80 | ((cp >> 12) & 0x3F)); out[2] = (char)(0x80 | ((cp >> 6) & 0x3F)); out[3] = (char)(0x80 | (cp & 0x3F)); return 4;
}

static int is_korean_cp(unsigned int c)
{
	return (c >= 0x1100 && c <= 0x11FF) || (c >= 0x3130 && c <= 0x318F) ||
	       (c >= 0xA960 && c <= 0xA97F) || (c >= 0xAC00 && c <= 0xD7AF) ||
	       (c >= 0xD7B0 && c <= 0xD7FF) || c == 0xFFE6;
}
static int is_japanese_cp(unsigned int c)
{
	return (c >= 0x3040 && c <= 0x30FF) || (c >= 0x31F0 && c <= 0x31FF) || (c >= 0xFF65 && c <= 0xFF9F);
}
static int is_chinese_cp(unsigned int c)
{
	return (c >= 0x3000 && c <= 0x303F) || (c >= 0x3100 && c <= 0x312F) ||
	       (c >= 0x3400 && c <= 0x4DBF) || (c >= 0x4E00 && c <= 0x9FFF) ||
	       (c >= 0xF900 && c <= 0xFAFF) || (c >= 0xFE30 && c <= 0xFE4F) ||
	       (c >= 0xFF00 && c <= 0xFFEF);
}
static int is_latin_cp(unsigned int c) { return c <= 0x052F; }

static char g_bookNames[73][64];
static char g_bookLangLoaded[16];
static int g_bookCacheLang = -1, g_bookCachePrim = -99, g_bookCacheN = -1;
static char g_bookCacheFile[96];

static const char *detect_bible_script_lang(void)
{
	if (g_prim < 0 || g_bib[0].n <= 0) return "L00";
	int lim = g_bib[0].n < 24 ? g_bib[0].n : 24;
	int cjk = 0, trad = 0, simp = 0, cyr = 0, uk = 0;
	int ar = 0, fa = 0, ur = 0;
	for (int i = 0; i < lim; i++) {
		const char *p = g_bib[0].v[i].t;
		if (!p) continue;
		while (*p) {
			if ((unsigned char)*p < 0x80) { p++; continue; }
			unsigned int cp = 0;
			p += utf8_decode_one(p, &cp);
			if (is_korean_cp(cp)) return "ko";
			if (is_japanese_cp(cp)) return "ja";
			if (is_chinese_cp(cp)) {
				cjk++;
				if (cp == 0x9019 || cp == 0x570B || cp == 0x8AAA || cp == 0x5011 || cp == 0x70BA ||
				    cp == 0x8207 || cp == 0x5F9E || cp == 0x4F86 || cp == 0x7D93 || cp == 0x5275 || cp == 0x9748) trad++;
				if (cp == 0x8FD9 || cp == 0x56FD || cp == 0x8BF4 || cp == 0x4EEC || cp == 0x4E3A ||
				    cp == 0x4E0E || cp == 0x4ECE || cp == 0x6765 || cp == 0x7ECF || cp == 0x521B || cp == 0x7075) simp++;
			}
			else if (cp >= 0x0590 && cp <= 0x05FF) return "he";
			else if ((cp >= 0x0370 && cp <= 0x03FF) || (cp >= 0x1F00 && cp <= 0x1FFF)) return "el";
			else if (cp >= 0x0900 && cp <= 0x097F) return "hi";
			else if (cp >= 0x0E00 && cp <= 0x0E7F) return "th";
			else if (cp >= 0x0980 && cp <= 0x09FF) return "bn";
			else if (cp >= 0x0B80 && cp <= 0x0BFF) return "ta";
			else if (cp >= 0x0C00 && cp <= 0x0C7F) return "te";
			else if (cp >= 0x0D00 && cp <= 0x0D7F) return "ml";
			else if (cp >= 0x0A80 && cp <= 0x0AFF) return "gu";
			else if (cp >= 0x0A00 && cp <= 0x0A7F) return "pa";
			else if (cp >= 0x0C80 && cp <= 0x0CFF) return "kn";
			else if (cp >= 0x1200 && cp <= 0x139F) return "am";
			else if (cp >= 0x1000 && cp <= 0x109F) return "my";
			else if (cp >= 0x1780 && cp <= 0x17FF) return "km";
			else if (cp >= 0x0530 && cp <= 0x058F) return "hy";
			else if (cp >= 0x10A0 && cp <= 0x10FF) return "ka";
			else if (cp >= 0x0600 && cp <= 0x06FF) {
				ar++;
				if (cp == 0x0679 || cp == 0x0688 || cp == 0x0691 || cp == 0x06BA || cp == 0x06D2) ur++;
				else if (cp == 0x067E || cp == 0x0686 || cp == 0x0698 || cp == 0x06AF || cp == 0x06CC) fa++;
			}
			else if (cp >= 0x0400 && cp <= 0x04FF) {
				cyr++;
				if (cp == 0x0407 || cp == 0x0457 || cp == 0x0404 || cp == 0x0454 || cp == 0x0490 || cp == 0x0491) uk++;
			}
		}
	}
	if (cjk > 0) return trad > simp ? "zh_tw" : "zh_cn";
	if (ar > 0) return ur > 0 ? "ur" : (fa > 0 ? "fa" : "ar");
	if (cyr > 0) return uk > 0 ? "L24" : "L23";
	return "L00";
}

static void detect_target_book_lang(char *outKey, int sz)
{
	if (g_appLang > 0 && g_appLang < N_APP_LANGS) {
		snprintf(outKey, (size_t)sz, "L%02d", g_appLang);
		return;
	}
	if (g_prim < 0 || g_bib[0].n <= 0) {
		snprintf(outKey, (size_t)sz, "L00");
		return;
	}
	char meta[220];
	snprintf(meta, sizeof meta, "%s|%s|%s", g_bib[0].lang, g_bib[0].ver, g_bib[0].file);
	for (int i = 0; meta[i]; i++) meta[i] = (char)tolower((unsigned char)meta[i]);
	if (strstr(meta, "chinese") || strstr(meta, "chi-") || strstr(meta, "cuv") || strstr(meta, "zh")) {
		if (strstr(meta, "trad") || strstr(meta, "big5") || strstr(meta, "cht") || strstr(meta, "taiwan") || strstr(meta, "hong")) {
			snprintf(outKey, (size_t)sz, "zh_tw"); return;
		}
		if (strstr(meta, "simp") || strstr(meta, "chs") || strstr(meta, "gb2312")) {
			snprintf(outKey, (size_t)sz, "zh_cn"); return;
		}
	}
	static const struct { const char *kw; const char *key; } MAP[] = {
		{"english", "L00"}, {"eng-", "L00"}, {"kjv", "L00"},
		{"korean", "ko"}, {"hangul", "ko"}, {"kor-", "ko"}, {"ko-", "ko"},
		{"japanese", "ja"}, {"nihongo", "ja"}, {"jpn-", "ja"}, {"ja-", "ja"},
		{"arabic", "ar"}, {"ara-", "ar"}, {"ar-", "ar"}, {"svd", "ar"},
		{"hebrew", "he"}, {"heb-", "he"}, {"he-", "he"}, {"wlc", "he"},
		{"greek", "el"}, {"grc-", "el"}, {"el-", "el"},
		{"hindi", "hi"}, {"hin-", "hi"}, {"hi-", "hi"},
		{"thai", "th"}, {"tha-", "th"}, {"th-", "th"},
		{"bengali", "bn"}, {"ben-", "bn"},
		{"tamil", "ta"}, {"tam-", "ta"},
		{"telugu", "te"}, {"tel-", "te"},
		{"malayalam", "ml"}, {"mal-", "ml"},
		{"gujarati", "gu"}, {"guj-", "gu"},
		{"punjabi", "pa"}, {"pan-", "pa"},
		{"kannada", "kn"}, {"kan-", "kn"},
		{"amharic", "am"}, {"amh-", "am"},
		{"burmese", "my"}, {"myanmar", "my"}, {"mya-", "my"},
		{"khmer", "km"}, {"khm-", "km"},
		{"armenian", "hy"}, {"arm-", "hy"}, {"hye-", "hy"},
		{"georgian", "ka"}, {"geo-", "ka"}, {"kat-", "ka"},
		{"persian", "fa"}, {"farsi", "fa"}, {"fas-", "fa"},
		{"urdu", "ur"}, {"urd-", "ur"},
		{"latin", "la"}, {"vulgate", "la"}, {"lat-", "la"},
		{"spanish", "L01"}, {"espanol", "L01"}, {"spa-", "L01"},
		{"portuguese", "L02"}, {"portugues", "L02"}, {"por-", "L02"},
		{"french", "L03"}, {"francais", "L03"}, {"fre-", "L03"}, {"fra-", "L03"},
		{"german", "L04"}, {"deutsch", "L04"}, {"deu-", "L04"}, {"ger-", "L04"},
		{"italian", "L05"}, {"italiano", "L05"}, {"ita-", "L05"},
		{"polish", "L06"}, {"polski", "L06"}, {"pol-", "L06"},
		{"dutch", "L07"}, {"nederlands", "L07"}, {"dut-", "L07"}, {"nld-", "L07"},
		{"romanian", "L08"}, {"romana", "L08"}, {"ron-", "L08"},
		{"hungarian", "L09"}, {"magyar", "L09"}, {"hun-", "L09"},
		{"czech", "L10"}, {"cze-", "L10"}, {"ces-", "L10"},
		{"slovak", "L11"}, {"slk-", "L11"},
		{"croatian", "L12"}, {"hrv-", "L12"},
		{"serbian", "L13"}, {"srp-", "L13"},
		{"slovenian", "L14"}, {"slv-", "L14"},
		{"swedish", "L15"}, {"svenska", "L15"}, {"swe-", "L15"},
		{"norwegian", "L16"}, {"norsk", "L16"}, {"nor-", "L16"},
		{"danish", "L17"}, {"dansk", "L17"}, {"dan-", "L17"},
		{"finnish", "L18"}, {"suomi", "L18"}, {"fin-", "L18"},
		{"latvian", "L19"}, {"estonian", "L21"}, {"lithuanian", "L20"}, {"catalan", "L22"},
		{"russian", "L23"}, {"synodal", "L23"}, {"rus-", "L23"},
		{"ukrainian", "L24"}, {"ukr-", "L24"},
		{"bulgarian", "L25"}, {"bul-", "L25"},
		{"turkish", "L26"}, {"tur-", "L26"},
		{"tagalog", "L27"}, {"tgl-", "L27"},
		{"cebuano", "L28"}, {"ceb-", "L28"},
		{"indonesian", "L32"}, {"ind-", "L32"},
		{"malay", "L33"}, {"msa-", "L33"},
		{"vietnamese", "L34"}, {"vie-", "L34"},
		{"swahili", "L35"}, {"swa-", "L35"},
		{"afrikaans", "L36"}, {"afr-", "L36"},
	};
	const char *scriptKey = detect_bible_script_lang();
	if (strcmp(scriptKey, "L00") != 0) {
		snprintf(outKey, (size_t)sz, "%s", scriptKey);
		return;
	}
	for (int i = 0; i < (int)(sizeof(MAP) / sizeof(MAP[0])); i++) {
		if (strstr(meta, MAP[i].kw)) {
			snprintf(outKey, (size_t)sz, "%s", MAP[i].key);
			return;
		}
	}
	snprintf(outKey, (size_t)sz, "L00");
}

static void books_ensure_lang(void)
{
	if (g_bookLangLoaded[0] && g_bookCacheLang == g_appLang && g_bookCachePrim == g_prim &&
	    g_bookCacheN == g_bib[0].n && !strcmp(g_bookCacheFile, g_bib[0].file)) return;
	g_bookCacheLang = g_appLang; g_bookCachePrim = g_prim; g_bookCacheN = g_bib[0].n;
	snprintf(g_bookCacheFile, sizeof g_bookCacheFile, "%s", g_bib[0].file);
	char key[16];
	detect_target_book_lang(key, sizeof key);
	if (g_bookLangLoaded[0] && !strcmp(g_bookLangLoaded, key)) return;
	for (int i = 0; i < 73; i++) snprintf(g_bookNames[i], sizeof g_bookNames[i], "%s", BOOKS[i]);
	if (strcmp(key, "L00") != 0) {
		FILE *f = fopen("app0:data/books.txt", "rb");
		if (f) {
			char tag[24], line[256];
			snprintf(tag, sizeof tag, "@%s", key);
			int found = 0, idx = 0;
			while (fgets(line, sizeof line, f)) {
				int l = (int)strlen(line);
				while (l > 0 && (line[l - 1] == '\n' || line[l - 1] == '\r')) line[--l] = 0;
				if (!found) {
					if (!strcmp(line, tag)) found = 1;
				} else {
					if (line[0] == '@' || idx >= 73) break;
					if (line[0]) snprintf(g_bookNames[idx], sizeof g_bookNames[idx], "%s", line);
					idx++;
				}
			}
			fclose(f);
		}
	}
	snprintf(g_bookLangLoaded, sizeof g_bookLangLoaded, "%s", key);
}

static const char *book_name(int b)
{
	books_ensure_lang();
	if (b >= 1 && b <= 73 && g_bookNames[b - 1][0]) return g_bookNames[b - 1];
	return BOOKS[(b >= 1 && b <= 73) ? (b - 1) : 0];
}

static void sysfont_init(void)
{
	const vita2d_system_pvf_config pvf5[] = {
		{ SCE_PVF_LANGUAGE_K, is_korean_cp },
		{ SCE_PVF_LANGUAGE_J, is_japanese_cp },
		{ SCE_PVF_LANGUAGE_C, is_chinese_cp },
		{ SCE_PVF_LANGUAGE_LATIN, is_latin_cp },
		{ SCE_PVF_DEFAULT_LANGUAGE_CODE, NULL },
	};
	const vita2d_system_pvf_config pvf4[] = {
		{ SCE_PVF_LANGUAGE_K, is_korean_cp },
		{ SCE_PVF_LANGUAGE_C, is_chinese_cp },
		{ SCE_PVF_LANGUAGE_LATIN, is_latin_cp },
		{ SCE_PVF_LANGUAGE_J, NULL },
	};
	const vita2d_system_pvf_config pvf3[] = {
		{ SCE_PVF_LANGUAGE_K, is_korean_cp },
		{ SCE_PVF_LANGUAGE_LATIN, is_latin_cp },
		{ SCE_PVF_LANGUAGE_J, NULL },
	};
	g_pvf = vita2d_load_system_pvf(5, pvf5);
	if (!g_pvf) g_pvf = vita2d_load_system_pvf(4, pvf4);
	if (!g_pvf) g_pvf = vita2d_load_system_pvf(3, pvf3);

	const vita2d_system_pgf_config pgf5[] = {
		{ SCE_FONT_LANGUAGE_KOREAN, is_korean_cp },
		{ SCE_FONT_LANGUAGE_JAPANESE, is_japanese_cp },
		{ SCE_FONT_LANGUAGE_CHINESE, is_chinese_cp },
		{ SCE_FONT_LANGUAGE_LATIN, is_latin_cp },
		{ SCE_FONT_LANGUAGE_DEFAULT, NULL },
	};
	const vita2d_system_pgf_config pgf4[] = {
		{ SCE_FONT_LANGUAGE_KOREAN, is_korean_cp },
		{ SCE_FONT_LANGUAGE_CJK, is_chinese_cp },
		{ SCE_FONT_LANGUAGE_JAPANESE, is_japanese_cp },
		{ SCE_FONT_LANGUAGE_DEFAULT, NULL },
	};
	const vita2d_system_pgf_config pgf3[] = {
		{ SCE_FONT_LANGUAGE_KOREAN, is_korean_cp },
		{ SCE_FONT_LANGUAGE_LATIN, is_latin_cp },
		{ SCE_FONT_LANGUAGE_DEFAULT, NULL },
	};
	if (!g_pvf) {
		g_font = vita2d_load_system_pgf(5, pgf5);
		if (!g_font) g_font = vita2d_load_system_pgf(4, pgf4);
		if (!g_font) g_font = vita2d_load_system_pgf(3, pgf3);
		if (!g_font) g_font = vita2d_load_default_pgf();
	}
}

static int scale_to_px(float s)
{
	int px = (int)(s * 18.0f + 0.5f);
	if (px < 10) px = 10;
	if (px > FONT_MAX_PX) px = FONT_MAX_PX;
	return px;
}

static void sysfont_fini(void)
{
	if (g_pvf) { vita2d_free_pvf(g_pvf); g_pvf = NULL; }
	if (g_font) { vita2d_free_pgf(g_font); g_font = NULL; }
	memset(g_sysSeen, 0, sizeof g_sysSeen);
	g_sysGlyphCount = 0;
}

static void sys_track_drawn_glyphs(const char *t)
{
	if (!t || g_inCurlTex || g_animActive || fabsf(g_dragX) > 1.0f) return;
	for (const char *p = t; *p; ) {
		unsigned int cp = 0;
		p += utf8_decode_one(p, &cp);
		if (cp >= 0x3000) {
			unsigned int idx = cp & 8191u;
			unsigned char bit = (unsigned char)(1u << (idx & 7u));
			if (!(g_sysSeen[idx >> 3] & bit)) {
				g_sysSeen[idx >> 3] |= bit;
				g_sysGlyphCount++;
			}
		}
	}
	int cell = scale_to_px(SIZES[g_sizeIdx]) + 5;
	int per = 512 / (cell > 1 ? cell : 1);
	int cap = per * per - 40;
	if (cap < 150) cap = 150;
	if (cap > 380) cap = 380;
	if (g_sysGlyphCount >= cap) {
		unsigned int key = ((unsigned int)g_screen << 24) | ((unsigned int)g_book << 16) | (unsigned int)g_chap;
		if (key != g_sysLastResetKey) {
			g_sysResetPending = 1;
			g_sysLastResetKey = key;
		}
	}
}

static void sys_draw_text(int x, int y, unsigned int c, float s, const char *t, int bold)
{
	sys_track_drawn_glyphs(t);
	if (g_pvf) {
		vita2d_pvf_draw_text(g_pvf, x, y, c, s, t);
		if (bold) vita2d_pvf_draw_text(g_pvf, x + 1, y, c, s, t);
	} else if (g_font) {
		vita2d_pgf_draw_text(g_font, x, y, c, s, t);
		if (bold) vita2d_pgf_draw_text(g_font, x + 1, y, c, s, t);
	}
}

static int sys_cjk_char_width(int kind, int px, float s)
{
	static const char *const REP[3] = { "\xED\x95\x9C", "\xE6\xBC\xA2", "\xE3\x81\x82" };
	if (!g_sysCjkAdv[kind][px]) {
		int w = g_pvf ? vita2d_pvf_text_width(g_pvf, s, REP[kind]) :
		        (g_font ? vita2d_pgf_text_width(g_font, s, REP[kind]) : px);
		if (w <= 0) w = px;
		g_sysCjkAdv[kind][px] = w;
	}
	return g_sysCjkAdv[kind][px];
}

static int sys_text_width(float s, const char *t)
{
	if (!t || !t[0]) return 0;
	int px = scale_to_px(s);
	int w = 0;
	const char *p = t;
	while (*p) {
		unsigned int cp = 0;
		int step = utf8_decode_one(p, &cp);
		if (is_korean_cp(cp)) {
			w += sys_cjk_char_width(0, px, s);
			p += step;
		} else if (is_chinese_cp(cp)) {
			w += sys_cjk_char_width(1, px, s);
			p += step;
		} else if (is_japanese_cp(cp)) {
			int adv = sys_cjk_char_width(2, px, s);
			w += (cp >= 0xFF65 && cp <= 0xFF9F) ? ((adv + 1) / 2) : adv;
			p += step;
		} else {
			char tmp[8];
			memcpy(tmp, p, (size_t)step);
			tmp[step] = 0;
			w += g_pvf ? vita2d_pvf_text_width(g_pvf, s, tmp) :
			     (g_font ? vita2d_pgf_text_width(g_font, s, tmp) : (px / 2));
			p += step;
		}
	}
	return w;
}

static int text_y_center(int boxY, int boxH, float scale)
{
	int px = scale_to_px(scale);
	int capH = (int)(px * 0.72f + 0.5f);
	return boxY + (boxH + capH) / 2;
}

static int icon_y_for_base(int baseY, float scale)
{
	return baseY - (int)(scale_to_px(scale) * 0.36f + 0.5f);
}

static int g_hlPad = 6;
static void hl_y_band(int base, int lh, float scale, int *hy, int *hh)
{
	int px = scale_to_px(scale);
	int ink = (int)(px * 0.97f + 0.5f);
	int pad = 6;
	if (ink + 2 * pad > lh - 2) pad = (lh - 2 - ink) / 2;
	if (pad < 2) pad = 2;
	int mid = base - (int)(px * 0.265f + 0.5f);
	int h = ink + 2 * pad;
	g_hlPad = pad;
	*hh = h;
	*hy = mid - h / 2;
}

static const char *const SCRIPT_FONT_PATHS[N_SCRIPT_FONTS] = {
	"app0:data/fonts/dejavu.ttf",
	"app0:data/fonts/devanagari.ttf",
	"app0:data/fonts/thai.ttf",
	"app0:data/fonts/bengali.ttf",
	"app0:data/fonts/tamil.ttf",
	"app0:data/fonts/telugu.ttf",
	"app0:data/fonts/malayalam.ttf",
	"app0:data/fonts/gujarati.ttf",
	"app0:data/fonts/gurmukhi.ttf",
	"app0:data/fonts/kannada.ttf",
	"app0:data/fonts/ethiopic.ttf",
	"app0:data/fonts/myanmar.ttf",
	"app0:data/fonts/khmer.ttf",
};

static vita2d_font *get_script_font(int slot, int px)
{
	if (slot < 0 || slot >= N_SCRIPT_FONTS) return NULL;
	px = (px + 1) & ~1;
	if (px < 12) px = 12;
	if (px > FONT_MAX_PX) px = FONT_MAX_PX;
	if (!g_sfTried[slot]) {
		g_sfTried[slot] = 1;
		g_sfBuf[slot] = load_file_mem(SCRIPT_FONT_PATHS[slot], &g_sfLen[slot]);
	}
	if (!g_sfBuf[slot]) return NULL;
	if (!g_sfFont[slot][px]) g_sfFont[slot][px] = vita2d_load_font_mem(g_sfBuf[slot], g_sfLen[slot]);
	return g_sfFont[slot][px];
}

static int is_rtl_cp(unsigned int cp)
{
	return (cp >= 0x0590 && cp <= 0x05FF) || (cp >= 0x0600 && cp <= 0x06FF) ||
	       (cp >= 0x0700 && cp <= 0x077F) || (cp >= 0x08A0 && cp <= 0x08FF) ||
	       (cp >= 0xFB1D && cp <= 0xFDFF) || (cp >= 0xFE70 && cp <= 0xFEFF);
}

static int has_rtl_utf8_n(const char *s, int len)
{
	if (!s || len <= 0) return 0;
	const char *p = s, *end = s + len;
	while (p < end && *p) {
		if ((unsigned char)*p < 0x80) { p++; continue; }
		unsigned int cp = 0;
		int step = utf8_decode_one(p, &cp);
		if (is_rtl_cp(cp)) return 1;
		p += step;
	}
	return 0;
}

static int is_arabic_tashkeel(unsigned int cp)
{
	return (cp >= 0x0610 && cp <= 0x061A) || (cp >= 0x064B && cp <= 0x065F) ||
	       cp == 0x0670 || (cp >= 0x06D6 && cp <= 0x06ED);
}

static int is_combining_mark(unsigned int cp)
{
	return is_arabic_tashkeel(cp) ||
	       (cp >= 0x0300 && cp <= 0x036F) ||
	       (cp >= 0x0591 && cp <= 0x05BD) || cp == 0x05BF ||
	       (cp >= 0x05C1 && cp <= 0x05C2) || (cp >= 0x05C4 && cp <= 0x05C7) ||
	       cp == 0x0E31 || (cp >= 0x0E34 && cp <= 0x0E3A) || (cp >= 0x0E47 && cp <= 0x0E4E) ||
	       (cp >= 0x0900 && cp <= 0x0903) || (cp >= 0x093A && cp <= 0x094F) || (cp >= 0x0951 && cp <= 0x0957) ||
	       (cp >= 0x102B && cp <= 0x103E) || (cp >= 0x17B4 && cp <= 0x17D3);
}

typedef struct { unsigned short cp, iso, fin, ini, med; } ArForm;
static const ArForm AR_FORMS[] = {
	{0x0621, 0xFE80, 0x0000, 0x0000, 0x0000},
	{0x0622, 0xFE81, 0xFE82, 0x0000, 0x0000},
	{0x0623, 0xFE83, 0xFE84, 0x0000, 0x0000},
	{0x0624, 0xFE85, 0xFE86, 0x0000, 0x0000},
	{0x0625, 0xFE87, 0xFE88, 0x0000, 0x0000},
	{0x0626, 0xFE89, 0xFE8A, 0xFE8B, 0xFE8C},
	{0x0627, 0xFE8D, 0xFE8E, 0x0000, 0x0000},
	{0x0628, 0xFE8F, 0xFE90, 0xFE91, 0xFE92},
	{0x0629, 0xFE93, 0xFE94, 0x0000, 0x0000},
	{0x062A, 0xFE95, 0xFE96, 0xFE97, 0xFE98},
	{0x062B, 0xFE99, 0xFE9A, 0xFE9B, 0xFE9C},
	{0x062C, 0xFE9D, 0xFE9E, 0xFE9F, 0xFEA0},
	{0x062D, 0xFEA1, 0xFEA2, 0xFEA3, 0xFEA4},
	{0x062E, 0xFEA5, 0xFEA6, 0xFEA7, 0xFEA8},
	{0x062F, 0xFEA9, 0xFEAA, 0x0000, 0x0000},
	{0x0630, 0xFEAB, 0xFEAC, 0x0000, 0x0000},
	{0x0631, 0xFEAD, 0xFEAE, 0x0000, 0x0000},
	{0x0632, 0xFEAF, 0xFEB0, 0x0000, 0x0000},
	{0x0633, 0xFEB1, 0xFEB2, 0xFEB3, 0xFEB4},
	{0x0634, 0xFEB5, 0xFEB6, 0xFEB7, 0xFEB8},
	{0x0635, 0xFEB9, 0xFEBA, 0xFEBB, 0xFEBC},
	{0x0636, 0xFEBD, 0xFEBE, 0xFEBF, 0xFEC0},
	{0x0637, 0xFEC1, 0xFEC2, 0xFEC3, 0xFEC4},
	{0x0638, 0xFEC5, 0xFEC6, 0xFEC7, 0xFEC8},
	{0x0639, 0xFEC9, 0xFECA, 0xFECB, 0xFECC},
	{0x063A, 0xFECD, 0xFECE, 0xFECF, 0xFED0},
	{0x0640, 0x0640, 0x0640, 0x0640, 0x0640},
	{0x0641, 0xFED1, 0xFED2, 0xFED3, 0xFED4},
	{0x0642, 0xFED5, 0xFED6, 0xFED7, 0xFED8},
	{0x0643, 0xFED9, 0xFEDA, 0xFEDB, 0xFEDC},
	{0x0644, 0xFEDD, 0xFEDE, 0xFEDF, 0xFEE0},
	{0x0645, 0xFEE1, 0xFEE2, 0xFEE3, 0xFEE4},
	{0x0646, 0xFEE5, 0xFEE6, 0xFEE7, 0xFEE8},
	{0x0647, 0xFEE9, 0xFEEA, 0xFEEB, 0xFEEC},
	{0x0648, 0xFEED, 0xFEEE, 0x0000, 0x0000},
	{0x0649, 0xFEEF, 0xFEF0, 0x0000, 0x0000},
	{0x064A, 0xFEF1, 0xFEF2, 0xFEF3, 0xFEF4},
	{0x0671, 0xFB50, 0xFB51, 0x0000, 0x0000},
	{0x067E, 0xFB56, 0xFB57, 0xFB58, 0xFB59},
	{0x0686, 0xFB7A, 0xFB7B, 0xFB7C, 0xFB7D},
	{0x0698, 0xFB8A, 0xFB8B, 0x0000, 0x0000},
	{0x06A9, 0xFB8E, 0xFB8F, 0xFB90, 0xFB91},
	{0x06AF, 0xFB92, 0xFB93, 0xFB94, 0xFB95},
	{0x06C0, 0xFBA4, 0xFBA5, 0x0000, 0x0000},
	{0x06C1, 0xFBA6, 0xFBA7, 0xFBA8, 0xFBA9},
	{0x06CC, 0xFBFC, 0xFBFD, 0xFBFE, 0xFBFF},
	{0x06D2, 0xFBAE, 0xFBAF, 0x0000, 0x0000},
};

static const ArForm *ar_lookup(unsigned int cp)
{
	if (cp >= 0x0621 && cp <= 0x063A) return &AR_FORMS[cp - 0x0621];
	if (cp >= 0x0640 && cp <= 0x064A) return &AR_FORMS[26 + (cp - 0x0640)];
	for (int i = 37; i < (int)(sizeof(AR_FORMS) / sizeof(AR_FORMS[0])); i++)
		if (AR_FORMS[i].cp == cp) return &AR_FORMS[i];
	return NULL;
}

static int ar_joins_left(unsigned int cp)
{
	const ArForm *f = ar_lookup(cp);
	return f && f->ini != 0;
}

static int ar_joins_right(unsigned int cp)
{
	const ArForm *f = ar_lookup(cp);
	return f && f->fin != 0;
}

static unsigned int bidi_mirror_cp(unsigned int cp)
{
	switch (cp) {
		case '(': return ')'; case ')': return '(';
		case '[': return ']'; case ']': return '[';
		case '{': return '}'; case '}': return '{';
		case 0x00AB: return 0x00BB; case 0x00BB: return 0x00AB;
		case 0x2039: return 0x203A; case 0x203A: return 0x2039;
		default: return cp;
	}
}

static int is_ltr_alnum_cp(unsigned int cp)
{
	return (cp >= '0' && cp <= '9') || (cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z') ||
	       (cp >= 0x0660 && cp <= 0x0669) || (cp >= 0x06F0 && cp <= 0x06F9);
}

static void bidi_shape_utf8(const char *in, char *out, int outSz)
{
	if (!in || !out || outSz < 2) { if (out && outSz > 0) out[0] = 0; return; }
	unsigned int raw[512];
	int n = 0;
	for (const char *p = in; *p && n < 510; ) p += utf8_decode_one(p, &raw[n++]);

	unsigned int shaped[512];
	int ns = 0;
	for (int i = 0; i < n && ns < 510; i++) {
		unsigned int cp = raw[i];
		if (is_arabic_tashkeel(cp)) { shaped[ns++] = cp; continue; }
		const ArForm *af = ar_lookup(cp);
		if (!af) { shaped[ns++] = bidi_mirror_cp(cp); continue; }

		int pi = i - 1;
		while (pi >= 0 && is_arabic_tashkeel(raw[pi])) pi--;
		int prevLeft = (pi >= 0) ? ar_joins_left(raw[pi]) : 0;

		if (cp == 0x0644) {
			int ni = i + 1;
			while (ni < n && is_arabic_tashkeel(raw[ni])) ni++;
			if (ni < n && (raw[ni] == 0x0622 || raw[ni] == 0x0623 || raw[ni] == 0x0625 || raw[ni] == 0x0627)) {
				unsigned int ligIso = 0xFEFB;
				if (raw[ni] == 0x0622) ligIso = 0xFEF5;
				else if (raw[ni] == 0x0623) ligIso = 0xFEF7;
				else if (raw[ni] == 0x0625) ligIso = 0xFEF9;
				shaped[ns++] = prevLeft ? (ligIso + 1) : ligIso;
				for (int k = i + 1; k < ni && ns < 510; k++) shaped[ns++] = raw[k];
				i = ni;
				continue;
			}
		}

		int ni = i + 1;
		while (ni < n && is_arabic_tashkeel(raw[ni])) ni++;
		int nextRight = (ni < n) ? ar_joins_right(raw[ni]) : 0;

		int joinPrev = prevLeft && af->fin != 0;
		int joinNext = nextRight && af->ini != 0;
		if (joinPrev && joinNext && af->med) shaped[ns++] = af->med;
		else if (joinPrev && af->fin) shaped[ns++] = af->fin;
		else if (joinNext && af->ini) shaped[ns++] = af->ini;
		else shaped[ns++] = af->iso;
	}

	struct { short st, cnt; } cl[512];
	int ncl = 0;
	for (int i = 0; i < ns; i++) {
		if (ncl > 0 && is_combining_mark(shaped[i])) {
			cl[ncl - 1].cnt++;
		} else {
			cl[ncl].st = (short)i;
			cl[ncl].cnt = 1;
			ncl++;
		}
	}

	for (int l = 0, r = ncl - 1; l < r; l++, r--) {
		short ts = cl[l].st, tc = cl[l].cnt;
		cl[l].st = cl[r].st; cl[l].cnt = cl[r].cnt;
		cl[r].st = ts; cl[r].cnt = tc;
	}

	int idx = 0;
	while (idx < ncl) {
		unsigned int b = shaped[cl[idx].st];
		if (!is_ltr_alnum_cp(b)) { idx++; continue; }
		int lastAlnum = idx, j = idx + 1;
		while (j < ncl) {
			unsigned int jb = shaped[cl[j].st];
			if (is_rtl_cp(jb)) break;
			if (is_ltr_alnum_cp(jb)) lastAlnum = j;
			j++;
		}
		for (int l = idx, r = lastAlnum; l < r; l++, r--) {
			short ts = cl[l].st, tc = cl[l].cnt;
			cl[l].st = cl[r].st; cl[l].cnt = cl[r].cnt;
			cl[r].st = ts; cl[r].cnt = tc;
		}
		idx = lastAlnum + 1;
	}

	int o = 0;
	for (int c = 0; c < ncl; c++) {
		for (int k = 0; k < cl[c].cnt; k++) {
			if (o + 5 >= outSz) break;
			o += utf8_encode_one(shaped[cl[c].st + k], out + o);
		}
	}
	out[o] = 0;
}

static int script_slot_for_cp(unsigned int cp)
{
	if (is_korean_cp(cp) || is_japanese_cp(cp) || is_chinese_cp(cp)) return -2;
	if (cp >= 0x0900 && cp <= 0x097F) return 1;
	if (cp >= 0x0E00 && cp <= 0x0E7F) return 2;
	if (cp >= 0x0980 && cp <= 0x09FF) return 3;
	if (cp >= 0x0B80 && cp <= 0x0BFF) return 4;
	if (cp >= 0x0C00 && cp <= 0x0C7F) return 5;
	if (cp >= 0x0D00 && cp <= 0x0D7F) return 6;
	if (cp >= 0x0A80 && cp <= 0x0AFF) return 7;
	if (cp >= 0x0A00 && cp <= 0x0A7F) return 8;
	if (cp >= 0x0C80 && cp <= 0x0CFF) return 9;
	if ((cp >= 0x1200 && cp <= 0x139F) || (cp >= 0x2D80 && cp <= 0x2DDF) || (cp >= 0xAB00 && cp <= 0xAB2F)) return 10;
	if (cp >= 0x1000 && cp <= 0x109F) return 11;
	if (cp >= 0x1780 && cp <= 0x17FF) return 12;
	if (cp < 0x80) return -1;
	if (is_rtl_cp(cp) || (cp >= 0x0370 && cp <= 0x03FF) || (cp >= 0x1F00 && cp <= 0x1FFF) ||
	    (cp >= 0x0530 && cp <= 0x058F) || (cp >= 0x10A0 && cp <= 0x10FF)) return 0;
	if (g_ftFace[0] && FT_Get_Char_Index(g_ftFace[0], cp) != 0) return -1;
	return 0;
}

static int ttf_supports_fam(int serif, const char *t)
{
	int baseSlot = serif ? 2 : 0;
	FT_Face face = g_ftFace[serif ? 1 : 0];
	if (!g_ttfBuf[baseSlot] || !t) return 0;
	const unsigned char *p = (const unsigned char *)t;
	while (*p) {
		if (*p < 0x80) { p++; continue; }
		if (!face) return 0;
		unsigned int cp = 0;
		int step = utf8_decode_one((const char *)p, &cp);
		if (cp == 0xFFFD && (unsigned char)p[0] >= 0x80) return 0;
		p += step;
		if (is_rtl_cp(cp) || FT_Get_Char_Index(face, cp) == 0) return 0;
	}
	return 1;
}

static vita2d_font *get_vfont_fam(int serif, int bold, int px)
{
	int base = (serif && g_ttfBuf[2]) ? 2 : 0;
	int slot = (bold && g_ttfBuf[base + 1]) ? (base + 1) : base;
	if (!g_ttfBuf[slot]) return NULL;
	if (!g_vf[slot][px]) g_vf[slot][px] = vita2d_load_font_mem(g_ttfBuf[slot], g_ttfLen[slot]);
	return g_vf[slot][px];
}

static int render_or_measure_fam(int draw, int x, int y, unsigned int c, float s, const char *t, int bold, int serif)
{
	if (!t || !t[0]) return 0;
	int px = scale_to_px(s);
	if (serif && g_ttfBuf[2] && ttf_supports_fam(1, t)) {
		vita2d_font *f = get_vfont_fam(1, bold, px);
		if (f) {
			if (draw) vita2d_font_draw_text(f, x, y, c, (unsigned int)px, t);
			return draw ? 0 : vita2d_font_text_width(f, (unsigned int)px, t);
		}
	}
	if (ttf_supports_fam(0, t)) {
		vita2d_font *f = get_vfont_fam(0, bold, px);
		if (f) {
			if (draw) vita2d_font_draw_text(f, x, y, c, (unsigned int)px, t);
			return draw ? 0 : vita2d_font_text_width(f, (unsigned int)px, t);
		}
	}

	char shapedBuf[1024];
	const char *src = t;
	if (has_rtl_utf8_n(t, (int)strlen(t))) {
		bidi_shape_utf8(t, shapedBuf, (int)sizeof(shapedBuf));
		src = shapedBuf;
	}

	int curX = x, totalW = 0;
	const char *p = src;
	while (*p) {
		unsigned int cp0 = 0;
		int step0 = utf8_decode_one(p, &cp0);
		int slot = script_slot_for_cp(cp0);
		const char *q = p + step0;
		int rlen = step0;
		while (*q && rlen < 500) {
			unsigned int cpn = 0;
			int stepn = utf8_decode_one(q, &cpn);
			int nslot = script_slot_for_cp(cpn);
			if (cpn == ' ' && (slot == 0 || slot == -2)) nslot = slot;
			if (nslot != slot) break;
			q += stepn;
			rlen += stepn;
		}
		char run[512];
		memcpy(run, p, (size_t)rlen);
		run[rlen] = 0;

		int needW = (!draw || *q != 0);
		int rw = 0;
		if (slot == -1) {
			vita2d_font *f = get_vfont_fam(serif, bold, px);
			if (f) {
				if (draw) vita2d_font_draw_text(f, curX, y, c, (unsigned int)px, run);
				if (needW) rw = vita2d_font_text_width(f, (unsigned int)px, run);
			} else {
				if (draw) sys_draw_text(curX, y, c, s, run, bold);
				if (needW) rw = sys_text_width(s, run);
			}
		} else if (slot == -2) {
			if (draw) sys_draw_text(curX, y, c, s, run, bold);
			if (needW) rw = sys_text_width(s, run);
		} else {
			vita2d_font *f = get_script_font(slot, px);
			if (f) {
				if (draw) {
					vita2d_font_draw_text(f, curX, y, c, (unsigned int)px, run);
					if (bold) vita2d_font_draw_text(f, curX + 1, y, c, (unsigned int)px, run);
				}
				if (needW) rw = vita2d_font_text_width(f, (unsigned int)px, run);
			} else {
				if (draw) sys_draw_text(curX, y, c, s, run, bold);
				if (needW) rw = sys_text_width(s, run);
			}
		}
		curX += rw;
		totalW += rw;
		p = q;
	}
	return totalW;
}

static void text_fam(int x, int y, unsigned int c, float s, const char *t, int bold, int serif)
{
	render_or_measure_fam(1, x, y, c, s, t, bold, serif);
}

static int twidth_fam(float s, const char *t, int bold, int serif)
{
	return render_or_measure_fam(0, 0, 0, 0, s, t, bold, serif);
}

static void text_ex(int x, int y, unsigned int c, float s, const char *t, int bold) { text_fam(x, y, c, s, t, bold, 0); }
static int twidth_ex(float s, const char *t, int bold) { return twidth_fam(s, t, bold, 0); }
static void text_serif(int x, int y, unsigned int c, float s, const char *t, int bold) { text_fam(x, y, c, s, t, bold, 1); }
static int twidth_serif(float s, const char *t, int bold) { return twidth_fam(s, t, bold, 1); }
static void text(int x, int y, unsigned int c, float s, const char *t)
{
	text_ex(x, y, c, s, t, 0);
	if (ttf_supports_fam(0, t)) {

		unsigned int a = ((c >> 24) & 255u) * 45u / 100u;
		text_ex(x + 1, y, (c & 0x00FFFFFFu) | (a << 24), s, t, 0);
	}
}
static void text_b(int x, int y, unsigned int c, float s, const char *t) { text_ex(x, y, c, s, t, 1); }
static int twidth(float s, const char *t) { return twidth_ex(s, t, 0); }
static int twidth_b(float s, const char *t) { return twidth_ex(s, t, 1); }
static vita2d_font *get_ifont(int px)
{
	if (!g_ttfBuf[4]) return NULL;
	if (!g_vf[4][px]) g_vf[4][px] = vita2d_load_font_mem(g_ttfBuf[4], g_ttfLen[4]);
	return g_vf[4][px];
}
static void text_i(int x, int y, unsigned int c, float s, const char *t)
{
	if (!t || !t[0]) return;
	int px = scale_to_px(s);
	vita2d_font *f = ttf_supports_fam(0, t) ? get_ifont(px) : NULL;
	if (f) vita2d_font_draw_text(f, x, y, c, (unsigned int)px, t);
	else text_ex(x, y, c, s, t, 0);
}
static int twidth_i(float s, const char *t)
{
	int px = scale_to_px(s);
	vita2d_font *f = ttf_supports_fam(0, t) ? get_ifont(px) : NULL;
	return f ? vita2d_font_text_width(f, (unsigned int)px, t) : twidth_ex(s, t, 0);
}

// ---- Controller Icons
#define BTN_TEX_SZ 48
static vita2d_texture *g_btnTex[5];

static float sdf_box(float px, float py, float bx, float by, float r)
{
	float qx = fabsf(px) - bx + r, qy = fabsf(py) - by + r;
	float mx = qx > 0.0f ? qx : 0.0f, my = qy > 0.0f ? qy : 0.0f;
	float m2 = qx > qy ? qx : qy;
	if (m2 > 0.0f) m2 = 0.0f;
	return sqrtf(mx * mx + my * my) + m2 - r;
}

static float sdf_eq_tri(float px, float py, float r)
{

	const float k = 1.7320508f;
	float x = fabsf(px) - r;
	float y = -py + r / k;
	if (x + k * y > 0.0f) {
		float nx = (x - k * y) * 0.5f;
		float ny = (-k * x - y) * 0.5f;
		x = nx; y = ny;
	}
	float cx = x;
	if (cx < -2.0f * r) cx = -2.0f * r;
	if (cx > 0.0f) cx = 0.0f;
	x -= cx;
	return -sqrtf(x * x + y * y) * (y < 0.0f ? -1.0f : 1.0f);
}

static void btn_icons_init(void)
{
	const float aa = 2.6f / (float)BTN_TEX_SZ;
	for (int k = 0; k < 5; k++) {
		vita2d_texture *t = vita2d_create_empty_texture(BTN_TEX_SZ, BTN_TEX_SZ);
		if (!t) continue;
		vita2d_texture_set_filters(t, SCE_GXM_TEXTURE_FILTER_LINEAR, SCE_GXM_TEXTURE_FILTER_LINEAR);
		unsigned int *px = (unsigned int *)vita2d_texture_get_datap(t);
		unsigned int stride = vita2d_texture_get_stride(t) / 4;
		for (int y = 0; y < BTN_TEX_SZ; y++) {
			float ny = ((float)y + 0.5f) / (float)BTN_TEX_SZ * 2.0f - 1.0f;
			for (int x = 0; x < BTN_TEX_SZ; x++) {
				float nx = ((float)x + 0.5f) / (float)BTN_TEX_SZ * 2.0f - 1.0f;
				float d = 1.0f;
				if (k < 4) {

					float rlen = sqrtf(nx * nx + ny * ny);
					float dRing = fabsf(rlen - 0.84f) - 0.085f;
					float dSym = 1.0f;
					if (k == 0) {
						dSym = sdf_eq_tri(nx, ny - 0.06f, 0.42f) - 0.065f;
					} else if (k == 1) {
						dSym = sdf_box(nx, ny, 0.39f, 0.39f, 0.085f);
					} else if (k == 2) {
						dSym = rlen - 0.44f;
					} else {
						float rx = (nx + ny) * 0.70710678f;
						float ry = (ny - nx) * 0.70710678f;
						float b1 = sdf_box(rx, ry, 0.46f, 0.145f, 0.065f);
						float b2 = sdf_box(rx, ry, 0.145f, 0.46f, 0.065f);
						dSym = b1 < b2 ? b1 : b2;
					}
					d = dRing < dSym ? dRing : dSym;
				} else {

					float b1 = sdf_box(nx, ny, 0.80f, 0.27f, 0.12f);
					float b2 = sdf_box(nx, ny, 0.27f, 0.80f, 0.12f);
					float pad = b1 < b2 ? b1 : b2;
					float hole = 0.14f - sqrtf(nx * nx + ny * ny);
					d = pad > hole ? pad : hole;
				}
				float a = 0.5f - d / aa;
				if (a < 0.0f) a = 0.0f;
				if (a > 1.0f) a = 1.0f;
				unsigned int ia = (unsigned int)(a * 255.0f + 0.5f);
				px[y * stride + x] = RGBA8(255, 255, 255, ia);
			}
		}
		g_btnTex[k] = t;
	}
}

static void btn_icons_fini(void)
{
	for (int k = 0; k < 5; k++) {
		if (g_btnTex[k]) { vita2d_free_texture(g_btnTex[k]); g_btnTex[k] = NULL; }
	}
}

static void draw_thick_seg(float x0, float y0, float x1, float y1, float thick, unsigned int c)
{
	float dx = x1 - x0, dy = y1 - y0;
	float len = sqrtf(dx * dx + dy * dy);
	if (len < 0.1f) return;
	float nx = -dy / len, ny = dx / len;
	int steps = (int)ceilf(thick * 2.0f);
	if (steps < 2) steps = 2;
	for (int i = 0; i <= steps; i++) {
		float o = ((float)i / (float)steps - 0.5f) * thick;
		vita2d_draw_line(x0 + nx * o, y0 + ny * o, x1 + nx * o, y1 + ny * o, c);
	}
}
static void draw_ps_btn_col(int cx, int cy, int r, char kind, unsigned int ic)
{
	int idx = (kind == 'T') ? 0 : (kind == 'S') ? 1 : (kind == 'O') ? 2 : 3;
	if (!g_btnTex[idx]) return;
	float sz = (float)(r * 2 + 2);
	float sc = sz / (float)BTN_TEX_SZ;
	vita2d_draw_texture_tint_scale(g_btnTex[idx], (float)cx - sz * 0.5f, (float)cy - sz * 0.5f, sc, sc, ic);
}
static void draw_dpad_icon(int cx, int cy, unsigned int c)
{
	if (!g_btnTex[4]) return;
	float sz = 16.0f;
	float sc = sz / (float)BTN_TEX_SZ;
	vita2d_draw_texture_tint_scale(g_btnTex[4], (float)cx - sz * 0.5f, (float)cy - sz * 0.5f, sc, sc, c);
}
static void draw_lr_icon(int cx, int cy, unsigned int c)
{
	vita2d_draw_rectangle(cx - 8, cy - 1, 17, 2, c);
	draw_thick_seg(cx - 9, cy, cx - 5, cy - 4, 1.5f, c);
	draw_thick_seg(cx - 9, cy, cx - 5, cy + 4, 1.5f, c);
	draw_thick_seg(cx + 9, cy, cx + 5, cy - 4, 1.5f, c);
	draw_thick_seg(cx + 9, cy, cx + 5, cy + 4, 1.5f, c);
}
// ---- UI Icons
enum {
	UI_IC_HOME = 0, UI_IC_BOOKMARK, UI_IC_BOOKMARK_FILL, UI_IC_PENCIL, UI_IC_HIGHLIGHT,
	UI_IC_SEARCH, UI_IC_GEAR, UI_IC_DOWNLOAD, UI_IC_POWER, UI_IC_PLAY,
	UI_IC_LIST, UI_IC_LAYOUT, UI_IC_CHECK, UI_IC_ARROW_DOWN, UI_IC_ARROW_LEFT, UI_IC_ARROW_RIGHT,
	UI_IC_COUNT
};
static vita2d_texture *g_uiTex[UI_IC_COUNT];

static float sdf_seg(float px, float py, float ax, float ay, float bx, float by)
{
	float pax = px - ax, pay = py - ay, bax = bx - ax, bay = by - ay;
	float h = (pax * bax + pay * bay) / (bax * bax + bay * bay + 1e-8f);
	if (h < 0.0f) h = 0.0f;
	if (h > 1.0f) h = 1.0f;
	float dx = pax - bax * h, dy = pay - bay * h;
	return sqrtf(dx * dx + dy * dy);
}
static float fmin2(float a, float b) { return a < b ? a : b; }

static void ui_icons_init(void)
{
	const float aa = 2.6f / (float)BTN_TEX_SZ;
	const float st = 0.088f;
	for (int k = 0; k < UI_IC_COUNT; k++) {
		vita2d_texture *t = vita2d_create_empty_texture(BTN_TEX_SZ, BTN_TEX_SZ);
		if (!t) continue;
		vita2d_texture_set_filters(t, SCE_GXM_TEXTURE_FILTER_LINEAR, SCE_GXM_TEXTURE_FILTER_LINEAR);
		unsigned int *px = (unsigned int *)vita2d_texture_get_datap(t);
		unsigned int stride = vita2d_texture_get_stride(t) / 4;
		for (int y = 0; y < BTN_TEX_SZ; y++) {
			float ny = ((float)y + 0.5f) / (float)BTN_TEX_SZ * 2.0f - 1.0f;
			for (int x = 0; x < BTN_TEX_SZ; x++) {
				float nx = ((float)x + 0.5f) / (float)BTN_TEX_SZ * 2.0f - 1.0f;
				float d = 1.0f;
				switch (k) {
				case UI_IC_HOME: {
					float r1 = sdf_seg(nx, ny, -0.74f, -0.02f, 0.0f, -0.70f);
					float r2 = sdf_seg(nx, ny, 0.0f, -0.70f, 0.74f, -0.02f);
					float w1 = sdf_seg(nx, ny, -0.52f, -0.14f, -0.52f, 0.68f);
					float w2 = sdf_seg(nx, ny, 0.52f, -0.14f, 0.52f, 0.68f);
					float wb = sdf_seg(nx, ny, -0.52f, 0.68f, 0.52f, 0.68f);
					d = fmin2(fmin2(r1, r2), fmin2(fmin2(w1, w2), wb)) - st;
					break;
				}
				case UI_IC_BOOKMARK: {
					float t1 = sdf_seg(nx, ny, -0.36f, -0.68f, 0.36f, -0.68f);
					float l1 = sdf_seg(nx, ny, -0.46f, -0.58f, -0.46f, 0.68f);
					float r1 = sdf_seg(nx, ny, 0.46f, -0.58f, 0.46f, 0.68f);
					float c1 = (nx < -0.36f && ny < -0.58f) ? fabsf(sqrtf((nx + 0.36f) * (nx + 0.36f) + (ny + 0.58f) * (ny + 0.58f)) - 0.10f) : 1.0f;
					float c2 = (nx > 0.36f && ny < -0.58f) ? fabsf(sqrtf((nx - 0.36f) * (nx - 0.36f) + (ny + 0.58f) * (ny + 0.58f)) - 0.10f) : 1.0f;
					float v1 = sdf_seg(nx, ny, -0.46f, 0.68f, 0.0f, 0.32f);
					float v2 = sdf_seg(nx, ny, 0.0f, 0.32f, 0.46f, 0.68f);
					d = fmin2(fmin2(fmin2(t1, fmin2(l1, r1)), fmin2(c1, c2)), fmin2(v1, v2)) - st;
					break;
				}
				case UI_IC_BOOKMARK_FILL: {
					float bx = sdf_box(nx, ny, 0.50f, 0.72f, 0.14f);
					float cut = ny - (0.30f + fabsf(nx) * 0.85f);
					d = bx > cut ? bx : cut;
					break;
				}
				case UI_IC_PENCIL: {

					float rx = (nx - ny) * 0.70710678f;
					float ry = (nx + ny) * 0.70710678f;
					float body = fabsf(sdf_box(rx - 0.10f, ry, 0.56f, 0.21f, 0.06f)) - st * 0.85f;
					float tip1 = sdf_seg(rx, ry, -0.46f, -0.21f, -0.78f, 0.0f) - st * 0.85f;
					float tip2 = sdf_seg(rx, ry, -0.46f, 0.21f, -0.78f, 0.0f) - st * 0.85f;
					float band = sdf_seg(rx, ry, 0.36f, -0.21f, 0.36f, 0.21f) - st * 0.8f;
					d = fmin2(fmin2(body, band), fmin2(tip1, tip2));
					break;
				}
				case UI_IC_HIGHLIGHT: {

					float px2 = nx - 0.04f, py2 = ny + 0.14f;
					float rx = (px2 - py2) * 0.70710678f;
					float ry = (px2 + py2) * 0.70710678f;
					float body = fabsf(sdf_box(rx - 0.12f, ry, 0.44f, 0.19f, 0.06f)) - st * 0.85f;
					float grip = sdf_seg(rx, ry, -0.18f, -0.19f, -0.18f, 0.19f) - st * 0.80f;
					float n1 = sdf_seg(rx, ry, -0.32f, -0.16f, -0.58f, -0.06f) - st * 0.82f;
					float n2 = sdf_seg(rx, ry, -0.32f, 0.16f, -0.50f, 0.16f) - st * 0.82f;
					float n3 = sdf_seg(rx, ry, -0.58f, -0.06f, -0.50f, 0.16f) - st * 0.82f;
					float uline = sdf_seg(nx, ny, -0.62f, 0.72f, 0.62f, 0.72f) - st * 0.95f;
					d = fmin2(fmin2(fmin2(body, grip), fmin2(n1, n2)), fmin2(n3, uline));
					break;
				}
				case UI_IC_SEARCH: {
					float r = sqrtf((nx + 0.16f) * (nx + 0.16f) + (ny + 0.16f) * (ny + 0.16f));
					float ring = fabsf(r - 0.46f) - st;
					float hdl = sdf_seg(nx, ny, 0.17f, 0.17f, 0.68f, 0.68f) - st;
					d = fmin2(ring, hdl);
					break;
				}
				case UI_IC_GEAR: {
					float r = sqrtf(nx * nx + ny * ny);
					float ang = atan2f(ny, nx);
					float tooth = 0.11f * cosf(ang * 8.0f);
					float outer = fabsf(r - (0.60f + tooth)) - st * 0.9f;
					float inner = fabsf(r - 0.25f) - st * 0.85f;
					d = fmin2(outer, inner);
					break;
				}
				case UI_IC_DOWNLOAD: {
					float stem = sdf_seg(nx, ny, 0.0f, -0.68f, 0.0f, 0.26f);
					float a1 = sdf_seg(nx, ny, -0.34f, -0.06f, 0.0f, 0.28f);
					float a2 = sdf_seg(nx, ny, 0.34f, -0.06f, 0.0f, 0.28f);
					float tr = sdf_seg(nx, ny, -0.64f, 0.66f, 0.64f, 0.66f);
					float tl = sdf_seg(nx, ny, -0.64f, 0.36f, -0.64f, 0.66f);
					float tr2 = sdf_seg(nx, ny, 0.64f, 0.36f, 0.64f, 0.66f);
					d = fmin2(fmin2(stem, fmin2(a1, a2)), fmin2(tr, fmin2(tl, tr2))) - st;
					break;
				}
				case UI_IC_POWER: {
					float r = sqrtf(nx * nx + ny * ny);
					float ring = fabsf(r - 0.58f) - st;
					if (ny < -0.18f && fabsf(nx) < 0.34f) ring = 1.0f;
					float bar = sdf_seg(nx, ny, 0.0f, -0.74f, 0.0f, -0.10f) - st;
					d = fmin2(ring, bar);
					break;
				}
				case UI_IC_PLAY: {
					float e1 = sdf_seg(nx, ny, -0.44f, -0.62f, -0.44f, 0.62f);
					float e2 = sdf_seg(nx, ny, -0.44f, -0.62f, 0.62f, 0.0f);
					float e3 = sdf_seg(nx, ny, -0.44f, 0.62f, 0.62f, 0.0f);
					d = fmin2(e1, fmin2(e2, e3)) - st;
					break;
				}
				case UI_IC_LIST: {
					float ys[3] = {-0.48f, 0.0f, 0.48f};
					for (int i = 0; i < 3; i++) {
						float dot = sqrtf((nx + 0.58f) * (nx + 0.58f) + (ny - ys[i]) * (ny - ys[i])) - 0.11f;
						float ln = sdf_seg(nx, ny, -0.22f, ys[i], 0.66f, ys[i]) - st;
						d = fmin2(d, fmin2(dot, ln));
					}
					break;
				}
				case UI_IC_LAYOUT: {
					float b1 = fabsf(sdf_box(nx + 0.36f, ny, 0.26f, 0.62f, 0.10f)) - st * 0.85f;
					float b2 = fabsf(sdf_box(nx - 0.36f, ny, 0.26f, 0.62f, 0.10f)) - st * 0.85f;
					d = fmin2(b1, b2);
					break;
				}
				case UI_IC_CHECK: {
					float s1 = sdf_seg(nx, ny, -0.58f, 0.04f, -0.14f, 0.48f);
					float s2 = sdf_seg(nx, ny, -0.14f, 0.48f, 0.64f, -0.44f);
					d = fmin2(s1, s2) - st * 1.15f;
					break;
				}
				case UI_IC_ARROW_DOWN: {
					d = sdf_eq_tri(nx, -(ny + 0.14f), 0.52f);
					break;
				}
				case UI_IC_ARROW_LEFT: {
					float s0 = sdf_seg(nx, ny, 0.58f, 0.0f, -0.56f, 0.0f);
					float s1 = sdf_seg(nx, ny, -0.16f, -0.40f, -0.58f, 0.0f);
					float s2 = sdf_seg(nx, ny, -0.16f, 0.40f, -0.58f, 0.0f);
					d = fmin2(s0, fmin2(s1, s2)) - st * 1.05f;
					break;
				}
				case UI_IC_ARROW_RIGHT: {
					float s0 = sdf_seg(nx, ny, -0.58f, 0.0f, 0.56f, 0.0f);
					float s1 = sdf_seg(nx, ny, 0.16f, -0.40f, 0.58f, 0.0f);
					float s2 = sdf_seg(nx, ny, 0.16f, 0.40f, 0.58f, 0.0f);
					d = fmin2(s0, fmin2(s1, s2)) - st * 1.05f;
					break;
				}
				}
				float a = 0.5f - d / aa;
				if (a < 0.0f) a = 0.0f;
				if (a > 1.0f) a = 1.0f;
				px[y * stride + x] = RGBA8(255, 255, 255, (unsigned int)(a * 255.0f + 0.5f));
			}
		}
		g_uiTex[k] = t;
	}
}

static void ui_icons_fini(void)
{
	for (int k = 0; k < UI_IC_COUNT; k++) {
		if (g_uiTex[k]) { vita2d_free_texture(g_uiTex[k]); g_uiTex[k] = NULL; }
	}
}

static void draw_ui_icon(int id, int cx, int cy, float sz, unsigned int c)
{
	if (id < 0 || id >= UI_IC_COUNT || !g_uiTex[id]) return;
	float sc = sz / (float)BTN_TEX_SZ;
	vita2d_draw_texture_tint_scale(g_uiTex[id], (float)cx - sz * 0.5f, (float)cy - sz * 0.5f, sc, sc, c);
}

static void draw_home_icon(int cx, int cy, unsigned int c, unsigned int doorCut)
{
	(void)doorCut;
	draw_ui_icon(UI_IC_HOME, cx, cy, 17.0f, c);
}
static void draw_dpad_dir(int cx, int cy, int dir, unsigned int c)
{
	draw_ui_icon(dir < 0 ? UI_IC_ARROW_LEFT : UI_IC_ARROW_RIGHT, cx, cy, 14.0f, c);
}
static unsigned int g_hintBg = 0;
static unsigned int badge_inner_bg(unsigned int fgCol)
{
	(void)fgCol;
	if (g_hintBg) return g_hintBg;
	return col_surf();
}

static void draw_shoulder_icon(int cx, int cy, char ch, unsigned int c)
{
	int x0 = cx - 10, y0 = cy - 8, w = 20, h = 16;
	unsigned int inBg = badge_inner_bg(c);
	rrect(x0, y0, w, h, 5, c);
	rrect(x0 + 2, y0 + 2, w - 4, h - 4, 3, inBg);
	char s[2] = {ch, 0};
	int tw = twidth_b(0.58f, s);
	text_b(cx - tw / 2, text_y_center(y0, h, 0.58f), c, 0.58f, s);
}
static void draw_oval_btn(int cx, int cy, int w, const char *lbl, unsigned int c)
{
	int x0 = cx - w / 2, y0 = cy - 8, h = 16;
	unsigned int inBg = badge_inner_bg(c);
	rrect(x0, y0, w, h, h / 2, c);
	rrect(x0 + 2, y0 + 2, w - 4, h - 4, (h - 4) / 2, inBg);
	int tw = twidth_b(0.52f, lbl);
	text_b(cx - tw / 2, text_y_center(y0, h, 0.52f), c, 0.52f, lbl);
}
static void draw_bookmark_icon(int x, int y, int filled, unsigned int c)
{
	draw_ui_icon(filled ? UI_IC_BOOKMARK_FILL : UI_IC_BOOKMARK, x + 5, y + 7, 16.0f, c);
}
static void draw_note_icon(int x, int y, unsigned int c)
{
	draw_ui_icon(UI_IC_PENCIL, x + 6, y + 7, 16.0f, c);
}
static void draw_highlight_icon(int x, int y, unsigned int c)
{
	draw_ui_icon(UI_IC_HIGHLIGHT, x + 6, y + 7, 16.0f, c);
}
static void draw_checkbox(int x, int y, int sz, int checked)
{
	if (checked) {
		rrect(x, y, sz, sz, 6, col_acc());
		draw_ui_icon(UI_IC_CHECK, x + sz / 2, y + sz / 2, (float)(sz - 6), col_on_acc());
	} else {
		rrect_border2(x, y, sz, sz, 6, col_dim(), col_card());
	}
}
static void draw_arrow_down(int cx, int cy, unsigned int c)
{
	draw_ui_icon(UI_IC_ARROW_DOWN, cx, cy, 14.0f, c);
}
static void draw_toggle(int x, int y, int on)
{
	int w = 50, h = 26;
	rrect_shadow(x, y, w, h, h / 2);
	rrect(x, y, w, h, h / 2, on ? col_acc() : col_pill());
	int tx = on ? (x + w - 23) : (x + 3);
	rrect(tx, y + 3, 20, 20, 10, 0xFFFFFFFF);
	rrect(tx + 6, y + 9, 8, 8, 4, on ? col_acc() : col_dim());
}
static void trunc_fit(char *s, float scale, int maxw);
static void draw_choice_pill(int x, int y, int w, int h, const char *val, float scale, unsigned int vcol, int active)
{
	if (active) {
		rrect_shadow(x, y, w, h, h / 2);
		rrect(x, y, w, h, h / 2, col_acc());
	} else {
		rrect_outline(x, y, w, h, h / 2, col_border(), col_surf());
	}
	char tmp[120];
	snprintf(tmp, sizeof tmp, "%s", val ? val : "");
	trunc_fit(tmp, scale, w - 44);
	text(x + 16, text_y_center(y, h, scale), active ? col_on_acc() : vcol, scale, tmp);
	draw_arrow_down(x + w - 18, y + h / 2, active ? col_on_acc() : col_fg());
}

// ---- Dropdown
enum { DROP_NONE = 0, DROP_LAYOUT, DROP_SIZE, DROP_THEME, DROP_VER1, DROP_VER2, DROP_APPLANG, DROP_VERACT };
typedef struct {
	int active, tag, count, sel, top, cur, orig;
	char title[80];
	char items[96][96];
	int vals[96];
} DropMenu;
static DropMenu g_drop;

static void drop_begin(int tag, const char *title, int curVal)
{
	g_drop.active = 1;
	g_drop.tag = tag;
	g_drop.count = 0;
	g_drop.sel = 0;
	g_drop.top = 0;
	g_drop.cur = curVal;
	g_drop.orig = curVal;
	snprintf(g_drop.title, sizeof g_drop.title, "%s", title ? title : "");
}
static void drop_add(const char *label, int val)
{
	if (g_drop.count >= 96) return;
	int idx = g_drop.count++;
	snprintf(g_drop.items[idx], sizeof g_drop.items[idx], "%s", label ? label : "");
	g_drop.vals[idx] = val;
	if (val == g_drop.cur) g_drop.sel = idx;
}
static void drop_finalize(void)
{
	int vis = g_drop.count < 7 ? g_drop.count : 7;
	if (vis < 1) vis = 1;
	g_drop.top = g_drop.sel - vis / 2;
	if (g_drop.top > g_drop.count - vis) g_drop.top = g_drop.count - vis;
	if (g_drop.top < 0) g_drop.top = 0;
}

static int hint_token(const char *h)
{
	if (h[0] != '{' || h[2] != '}') return 0;
	char k = h[1];
	return k == 'X' || k == 'O' || k == 'T' || k == 'S' || k == 'D' || k == 'A' ||
	       k == '<' || k == '>' || k == 'L' || k == 'R' || k == 'E' || k == 'M';
}
static int hint_tok_width(char k)
{
	if (k == 'M') return 44;
	if (k == 'E') return 32;
	if (k == 'A' || k == 'L' || k == 'R') return 22;
	if (k == '<' || k == '>') return 14;
	return 18;
}

static void draw_hint(int x, int y, unsigned int c, float s, const char *h)
{
	char buf[256];
	int i = 0, bi = 0, iy = icon_y_for_base(y, s);
	while (h[i]) {
		if (hint_token(h + i)) {
			if (bi > 0) { buf[bi] = 0; text(x, y, c, s, buf); x += twidth(s, buf); bi = 0; }
			char k = h[i + 1];
			if (k == 'D') draw_dpad_icon(x + 7, iy, c);
			else if (k == 'A') draw_lr_icon(x + 10, iy, c);
			else if (k == '<') draw_dpad_dir(x + 6, iy, -1, c);
			else if (k == '>') draw_dpad_dir(x + 6, iy, 1, c);
			else if (k == 'L' || k == 'R') draw_shoulder_icon(x + 10, iy, k, c);
			else if (k == 'E') draw_oval_btn(x + 15, iy, 28, "SEL", c);
			else if (k == 'M') draw_oval_btn(x + 21, iy, 40, "START", c);
			else draw_ps_btn_col(x + 7, iy, 8, k, c);
			x += hint_tok_width(k);
			i += 3;
		} else {
			if (bi < 254) buf[bi++] = h[i];
			i++;
		}
	}
	if (bi > 0) { buf[bi] = 0; text(x, y, c, s, buf); }
}

static int hint_width(float s, const char *h)
{
	char buf[256];
	int i = 0, bi = 0, w = 0;
	while (h[i]) {
		if (hint_token(h + i)) {
			if (bi > 0) { buf[bi] = 0; w += twidth(s, buf); bi = 0; }
			w += hint_tok_width(h[i + 1]);
			i += 3;
		} else {
			if (bi < 254) buf[bi++] = h[i];
			i++;
		}
	}
	if (bi > 0) { buf[bi] = 0; w += twidth(s, buf); }
	return w;
}

static void trunc_fit(char *s, float scale, int maxw);
static void pill_w(int x, int y, int w, int h, const char *label, float scale, unsigned int border, unsigned int fill, unsigned int tcol)
{
	rrect_outline(x, y, w, h, h / 2, border, fill);
	int tw = hint_width(scale, label);
	unsigned int prevBg = g_hintBg;
	g_hintBg = fill;
	draw_hint(x + (w - tw) / 2, text_y_center(y, h, scale), tcol, scale, label);
	g_hintBg = prevBg;
}
static int pill_h(int x, int y, int h, const char *label, float scale, unsigned int border, unsigned int fill, unsigned int tcol)
{
	int w = hint_width(scale, label) + 24;
	pill_w(x, y, w, h, label, scale, border, fill, tcol);
	return w;
}

static void trunc_fit_b(char *s, float scale, int maxw);

static void bars(const char *title, const char *right, const char *hint)
{
	char t[160];
	snprintf(t, sizeof t, "%s", title ? title : "");
	int rightW = right ? (hint_width(0.84f, right) + 40) : 0;
	int maxTitleW = SCR_W - 48 - rightW;
	if (maxTitleW < 180) maxTitleW = 180;
	trunc_fit_b(t, 1.25f, maxTitleW);
	text_b(24, text_y_center(6, 30, 1.25f), col_fg(), 1.25f, t);
	if (right) {
		int w = hint_width(0.84f, right) + 24;
		pill_w(SCR_W - 24 - w, 6, w, 30, right, 0.84f, 0, col_surf(), col_fg());
	}
	if (hint) draw_hint(24, SCR_H - 12, col_dim(), 0.78f, hint);
}

static void trunc_fit_ex(char *s, float scale, int maxw, int bold)
{
	if (!s || maxw <= 16) return;
	int n = (int)strlen(s);
	while (n > 3 && (bold == 2 ? twidth_i(scale, s) : twidth_ex(scale, s, bold)) > maxw) {
		n--;
		while (n > 3 && ((unsigned char)s[n] & 0xC0) == 0x80) n--;
		s[n] = 0;
		if (n > 3) { s[n - 1] = '.'; s[n - 2] = '.'; }
	}
}

static void trunc_fit(char *s, float scale, int maxw) { trunc_fit_ex(s, scale, maxw, 0); }
static void trunc_fit_b(char *s, float scale, int maxw) { trunc_fit_ex(s, scale, maxw, 1); }

static int wrap_ex(int draw, int x, int y, int maxw, int lineStep, int maxLines, unsigned int col, float scale, int bold, const char *s)
{
	if (!s || !s[0] || maxLines <= 0) return 0;
	const char *p = s;
	int drawn = 0;
	while (*p && drawn < maxLines) {
		while (*p == ' ') p++;
		if (!*p) break;
		char line[512];
		if (drawn == maxLines - 1) {
			snprintf(line, sizeof line, "%s", p);
			trunc_fit_ex(line, scale, maxw, bold);
			if (draw) {
				if (bold == 2) text_i(x, y + drawn * lineStep, col, scale, line);
				else text_ex(x, y + drawn * lineStep, col, scale, line, bold);
			}
			drawn++;
			break;
		}
		int len = 0, lastSp = -1;
		while (p[len] && len < (int)sizeof(line) - 2) {
			line[len] = p[len];
			line[len + 1] = 0;
			if (p[len] == ' ') lastSp = len;
			if (((unsigned char)p[len + 1] & 0xC0) == 0x80) { len++; continue; }
			if ((bold == 2 ? twidth_i(scale, line) : twidth_ex(scale, line, bold)) > maxw) {
				if (lastSp > 0) len = lastSp;
				else if (len > 1) {
					len--;
					while (len > 1 && ((unsigned char)p[len] & 0xC0) == 0x80) len--;
				}
				break;
			}
			len++;
		}
		if (len <= 0) break;
		memcpy(line, p, (size_t)len);
		line[len] = 0;
		while (len > 0 && line[len - 1] == ' ') line[--len] = 0;
		if (draw) {
			if (bold == 2) text_i(x, y + drawn * lineStep, col, scale, line);
			else text_ex(x, y + drawn * lineStep, col, scale, line, bold);
		}
		drawn++;
		p += len;
		while (*p == ' ') p++;
	}
	return drawn;
}
static int draw_wrapped_text(int x, int y, int maxw, int lineStep, int maxLines, unsigned int col, float scale, int bold, const char *s)
{
	return wrap_ex(1, x, y, maxw, lineStep, maxLines, col, scale, bold, s);
}

typedef const char *(*RowFn)(int i, char *buf, int sz);
static int (*g_rowActFn)(int) = NULL;
static const char *(*g_rowNoteFn)(int) = NULL;
static void draw_list(int n, RowFn fn, int sel, int *top, int rowh, int y0, int y1)
{
	rrect_outline(20, 50, SCR_W - 40, 432, 18, col_border(), col_card());
	int visible = (y1 - y0) / rowh;
	if (*top < 0) *top = 0;
	int hasSb = (n > visible);
	int rowW = hasSb ? (SCR_W - 84) : (SCR_W - 64);
	char buf[200];
	for (int i = 0; i < visible && *top + i < n; i++) {
		int idx = *top + i, y = y0 + i * rowh;
		int act = (g_rowActFn && g_rowActFn(idx));
		if (act) rrect_border2(32, y + 3, rowW, rowh - 6, (rowh - 6) / 2, col_acc(), idx == sel ? col_sel() : col_pri());
		else if (idx == sel) {
			rrect(32, y + 3, rowW, rowh - 6, (rowh - 6) / 2, col_sel());
		}
		const char *t = fn(idx, buf, sizeof buf);
		char tmp[200];
		snprintf(tmp, sizeof tmp, "%s", t);
		const char *note = g_rowNoteFn ? g_rowNoteFn(idx) : NULL;
		int noteW = note ? twidth_i(0.88f, note) + 14 : 0;
		trunc_fit(tmp, 1.0f, rowW - 52 - noteW);
		text(50, text_y_center(y + 3, rowh - 6, 1.0f), col_fg(), 1.0f, tmp);
		if (note) text_i(50 + twidth(1.0f, tmp) + 14, text_y_center(y + 3, rowh - 6, 0.88f), col_acc(), 0.88f, note);
	}
	if (hasSb) {
		int trackH = y1 - y0 - 16, barH = (trackH * visible) / n;
		if (barH < 24) barH = 24;
		int maxTop = n - visible, barY = y0 + 8 + (maxTop > 0 ? ((trackH - barH) * (*top)) / maxTop : 0);
		rrect(SCR_W - 36, y0 + 8, 6, trackH, 3, col_surf());
		rrect(SCR_W - 36, barY, 6, barH, 3, col_dim());
	}
	if (n == 0) text(50, y0 + 36, col_dim(), 1.0f, "(nothing here)");
}

// ---- Modals
static unsigned int pad_down_wait(void)
{
	static SceCtrlData prev;
	SceCtrlData p;
	sceCtrlPeekBufferPositive(0, &p, 1);
	unsigned int d = p.buttons & ~prev.buttons;
	prev = p;
	return d;
}

static int message_box(const char *l1, const char *l2, int ask)
{
	int tprev = 1;
	while (1) {
		unsigned int d = pad_down_wait();
		SceTouchData td;
		sceTouchPeek(SCE_TOUCH_PORT_FRONT, &td, 1);
		int tn = td.reportNum > 0, tx = tn ? td.report[0].x / 2 : 0, ty = tn ? td.report[0].y / 2 : 0;
		int tap = tn && !tprev;
		tprev = tn;
		begin_frame();
		vita2d_draw_rectangle(0, 0, SCR_W, SCR_H, RGBA8(0, 0, 0, 90));
		rrect_outline(170, 140, 620, 250, 22, col_border(), col_card());
		int l1n = draw_wrapped_text(204, 194, 552, 28, 2, col_fg(), 1.15f, 1, l1);
		if (l2) draw_wrapped_text(204, 194 + l1n * 30 + 10, 552, 24, 2, col_dim(), 0.92f, 0, l2);
		vita2d_draw_rectangle(194, 306, 572, 1, col_border());
		if (ask) {
			int w2 = pill_h(204, 326, 36, "{O} No", 0.95f, 0, col_surf(), col_fg());
			int w1 = pill_h(204 + w2 + 14, 326, 36, "{X} Yes", 0.95f, 0, col_acc(), col_on_acc());
			if (tap && ty >= 320 && ty <= 368) {
				if (tx >= 200 && tx <= 204 + w2 + 6) { g_flushInput = 1; return 0; }
				if (tx >= 204 + w2 + 8 && tx <= 204 + w2 + 14 + w1 + 6) { g_flushInput = 1; return 1; }
			}
		} else {
			int w1 = pill_h(204, 326, 36, "{X} OK", 0.95f, 0, col_acc(), col_on_acc());
			if (tap && ty >= 320 && ty <= 368 && tx >= 200 && tx <= 204 + w1 + 6) { g_flushInput = 1; return 1; }
		}
		end_frame();
		if (d & SCE_CTRL_CROSS) { g_flushInput = 1; return 1; }
		if (d & SCE_CTRL_CIRCLE) { g_flushInput = 1; return 0; }
	}
}

static int choice_box(const char *l1, const char *l2, const char *opt1, const char *opt2, const char *optBack)
{
	int tprev = 1;
	while (1) {
		unsigned int d = pad_down_wait();
		SceTouchData td;
		sceTouchPeek(SCE_TOUCH_PORT_FRONT, &td, 1);
		int tn = td.reportNum > 0, tx = tn ? td.report[0].x / 2 : 0, ty = tn ? td.report[0].y / 2 : 0;
		int tap = tn && !tprev;
		tprev = tn;
		begin_frame();
		vita2d_draw_rectangle(0, 0, SCR_W, SCR_H, RGBA8(0, 0, 0, 90));
		rrect_outline(130, 140, 700, 250, 22, col_border(), col_card());
		int l1n = draw_wrapped_text(164, 194, 632, 28, 2, col_fg(), 1.14f, 1, l1);
		if (l2) draw_wrapped_text(164, 194 + l1n * 30 + 10, 632, 24, 2, col_dim(), 0.92f, 0, l2);
		vita2d_draw_rectangle(154, 306, 652, 1, col_border());
		int w3 = optBack ? pill_h(164, 326, 36, optBack, 0.88f, 0, col_surf(), col_fg()) : 0;
		int x2 = 164 + (w3 ? w3 + 12 : 0);
		int w2 = pill_h(x2, 326, 36, opt2, 0.88f, 0, col_pri(), col_on_pri());
		int x1 = x2 + w2 + 12;
		int w1 = pill_h(x1, 326, 36, opt1, 0.88f, 0, col_acc(), col_on_acc());
		if (tap && ty >= 320 && ty <= 368) {
			if (w3 && tx >= 160 && tx <= 164 + w3 + 6) { g_flushInput = 1; return 0; }
			if (tx >= x2 - 4 && tx <= x2 + w2 + 6) { g_flushInput = 1; return 2; }
			if (tx >= x1 - 4 && tx <= x1 + w1 + 6) { g_flushInput = 1; return 1; }
		}
		end_frame();
		if (d & SCE_CTRL_CROSS) { g_flushInput = 1; return 1; }
		if (d & SCE_CTRL_SQUARE) { g_flushInput = 1; return 2; }
		if (d & SCE_CTRL_CIRCLE) { g_flushInput = 1; return 0; }
	}
}

typedef struct { int x, y, w, h, code; } Key;
enum { K_SHIFT = -1, K_SPACE = -2, K_DEL = -3, K_SYM = -4, K_GO = -5, K_CLEAR = -6 };

static unsigned int mix_col(unsigned int a, unsigned int b, int t)
{
	int r = ((int)(a & 0xFF) * (256 - t) + (int)(b & 0xFF) * t) >> 8;
	int g = ((int)((a >> 8) & 0xFF) * (256 - t) + (int)((b >> 8) & 0xFF) * t) >> 8;
	int bl = ((int)((a >> 16) & 0xFF) * (256 - t) + (int)((b >> 16) & 0xFF) * t) >> 8;
	return RGBA8(r, g, bl, 255);
}

static void osk_icon_shift(int cx, int cy, int filled, unsigned int c)
{
	const int px[7] = {0, -12, -5, -5, 5, 5, 12}, py[7] = {-12, 0, 0, 10, 10, 0, 0};
	if (filled) {
		for (int yy = -12; yy <= 10; yy++) {
			int hw = yy <= 0 ? yy + 12 : 5;
			vita2d_draw_rectangle(cx - hw, cy + yy, hw * 2 + 1, 1, c);
		}
		return;
	}
	for (int i = 0; i < 7; i++) {
		int j = (i + 1) % 7;
		draw_thick_seg((float)(cx + px[i]), (float)(cy + py[i]), (float)(cx + px[j]), (float)(cy + py[j]), 2.0f, c);
	}
}

static void osk_icon_backspace(int cx, int cy, unsigned int c)
{
	const int px[5] = {-14, -6, 13, 13, -6}, py[5] = {0, -9, -9, 9, 9};
	for (int i = 0; i < 5; i++) {
		int j = (i + 1) % 5;
		draw_thick_seg((float)(cx + px[i]), (float)(cy + py[i]), (float)(cx + px[j]), (float)(cy + py[j]), 2.0f, c);
	}
	draw_thick_seg((float)(cx - 2), (float)(cy - 4), (float)(cx + 6), (float)(cy + 4), 2.0f, c);
	draw_thick_seg((float)(cx + 6), (float)(cy - 4), (float)(cx - 2), (float)(cy + 4), 2.0f, c);
}

static const char *osk_action_label(const char *title)
{
	if (!title) return "Done";
	if (strstr(title, "Filter")) return "Filter";
	if (strstr(title, "Search")) return "Search";
	if (!strncmp(title, "Go to", 5)) return "Go";
	if (!strncmp(title, "Note", 4)) return "Save";
	return "Done";
}

static int osk_build(Key *keys, int layer)
{
	static const char *L0[3] = {"qwertyuiop", "asdfghjkl", "zxcvbnm"};
	static const char *L1[3] = {"-/:;()$&@\"", ".,?!'#%+=", "_\\|~<>*"};
	const char **rw = layer ? L1 : L0;
	const int kx0 = 19, ky0 = 164, pw = 93, ph = 64, kw = pw - 8, kh = 56;
	const int wide = pw * 3 / 2 - 8;
	int nk = 0;
	for (int c = 0; c < 10; c++) keys[nk++] = (Key){kx0 + c * pw, ky0, kw, kh, "1234567890"[c]};
	for (int c = 0; c < 10; c++) keys[nk++] = (Key){kx0 + c * pw, ky0 + ph, kw, kh, rw[0][c]};
	for (int c = 0; c < 9; c++) keys[nk++] = (Key){kx0 + pw / 2 + c * pw, ky0 + 2 * ph, kw, kh, rw[1][c]};
	keys[nk++] = (Key){kx0, ky0 + 3 * ph, wide, kh, layer ? K_CLEAR : K_SHIFT};
	for (int c = 0; c < 7; c++) keys[nk++] = (Key){kx0 + pw * 3 / 2 + c * pw, ky0 + 3 * ph, kw, kh, rw[2][c]};
	keys[nk++] = (Key){kx0 + pw * 17 / 2, ky0 + 3 * ph, wide, kh, K_DEL};
	keys[nk++] = (Key){kx0, ky0 + 4 * ph, 2 * pw - 8, kh, K_SYM};
	keys[nk++] = (Key){kx0 + 2 * pw, ky0 + 4 * ph, 6 * pw - 8, kh, K_SPACE};
	keys[nk++] = (Key){kx0 + 8 * pw, ky0 + 4 * ph, 2 * pw - 8, kh, K_GO};
	return nk;
}

static int osk_input(const char *title, const char *init, char *out, int outsz)
{
	Key keys[48];
	int layer = 0;
	int nk = osk_build(keys, layer);
	const char *act = osk_action_label(title);
	static const char *shifted = "!@#$%^&*()";
	char buf[256];
	snprintf(buf, sizeof buf, "%s", init);
	int len = strlen(buf), shift = 0, sel = 11, wasTouch = 1 , maxlen = (outsz < 200 ? outsz : 200) - 2;
	SceCtrlData prev; memset(&prev, 0, sizeof prev);
	int result = -1;
	while (result < 0) {
		SceCtrlData p;
		sceCtrlPeekBufferPositive(0, &p, 1);
		unsigned pb = p.buttons;
		if (p.lx < 64) pb |= SCE_CTRL_LEFT; else if (p.lx > 192) pb |= SCE_CTRL_RIGHT;
		if (p.ly < 64) pb |= SCE_CTRL_UP; else if (p.ly > 192) pb |= SCE_CTRL_DOWN;
		unsigned d = pb & ~prev.buttons;
		prev = p; prev.buttons = pb;
		SceTouchData td;
		sceTouchPeek(SCE_TOUCH_PORT_FRONT, &td, 1);
		int now = td.reportNum > 0, tx = now ? td.report[0].x / 2 : 0, ty = now ? td.report[0].y / 2 : 0;
		int press = -1000;
		nk = osk_build(keys, layer);
		if (d & (SCE_CTRL_UP | SCE_CTRL_DOWN | SCE_CTRL_LEFT | SCE_CTRL_RIGHT)) {
			int dx = (d & SCE_CTRL_RIGHT) ? 1 : (d & SCE_CTRL_LEFT) ? -1 : 0, dy = (d & SCE_CTRL_DOWN) ? 1 : (d & SCE_CTRL_UP) ? -1 : 0;
			int cx = keys[sel].x + keys[sel].w / 2, cy = keys[sel].y + keys[sel].h / 2, best = -1, bs = 1 << 30;
			for (int i = 0; i < nk; i++) {
				int ox = keys[i].x + keys[i].w / 2 - cx, oy = keys[i].y + keys[i].h / 2 - cy;
				int main_ = dx ? ox * dx : oy * dy, cross = dx ? abs(oy) : abs(ox);
				if (main_ <= 4) continue;
				int sc = main_ + cross * 3;
				if (sc < bs) { bs = sc; best = i; }
			}
			if (best >= 0) sel = best;
		}
		if (d & SCE_CTRL_CROSS) press = keys[sel].code;
		if (d & SCE_CTRL_SQUARE) press = K_DEL;
		if (d & SCE_CTRL_TRIANGLE) press = K_SPACE;
		if (d & SCE_CTRL_LTRIGGER) press = K_SHIFT;
		if (d & SCE_CTRL_RTRIGGER) press = K_SYM;
		if (d & SCE_CTRL_CIRCLE) result = 0;
		if (d & SCE_CTRL_START) result = 1;
		if (now && !wasTouch) {
			if (ty < 80 && tx > SCR_W - 150) result = 1;
			else if (ty < 80 && tx > SCR_W - 300) result = 0;
			for (int i = 0; i < nk; i++)
				if (tx >= keys[i].x && tx < keys[i].x + keys[i].w + 6 && ty >= keys[i].y && ty < keys[i].y + keys[i].h + 6) { sel = i; press = keys[i].code; }
		}
		wasTouch = now;
		if (press != -1000) {
			if (press == K_SHIFT) { if (!layer) shift = !shift; }
			else if (press == K_SYM) { layer = !layer; shift = 0; }
			else if (press == K_GO) result = 1;
			else if (press == K_CLEAR) len = 0;
			else if (press == K_SPACE) { if (len < maxlen) buf[len++] = ' '; }
			else if (press == K_DEL) { if (len > 0) len--; }
			else if (press > 0 && len < maxlen) {
				char ch = press;
				if (shift && !layer) {
					if (isalpha((unsigned char)ch)) ch = toupper((unsigned char)ch);
					else if (ch >= '0' && ch <= '9') ch = shifted[ch == '0' ? 9 : ch - '1'];
				}
				buf[len++] = ch;
				shift = 0;
			}
		}
		buf[len] = 0;
		nk = osk_build(keys, layer);

		begin_frame();
		char doneL[40]; snprintf(doneL, sizeof doneL, "{M} %s", act);
		int cwBtn = hint_width(0.85f, "{O} Cancel") + 24;
		int dwBtn = hint_width(0.85f, doneL) + 24;
		char oskT[120]; snprintf(oskT, sizeof oskT, "%s", title ? title : "");
		trunc_fit_b(oskT, 1.20f, SCR_W - 68 - cwBtn - dwBtn);
		text_b(24, text_y_center(14, 28, 1.20f), col_fg(), 1.20f, oskT);
		pill_w(SCR_W - 20 - dwBtn, 14, dwBtn, 30, doneL, 0.85f, 0, col_acc(), col_on_acc());
		pill_w(SCR_W - 20 - dwBtn - 12 - cwBtn, 14, cwBtn, 30, "{O} Cancel", 0.85f, 0, col_surf(), col_fg());

		rrect_outline(20, 62, SCR_W - 40, 76, 14, col_acc(), col_card());
		char shown[256]; snprintf(shown, sizeof shown, "%s", buf);
		int off = 0;
		while (shown[off] && twidth(1.2f, shown + off) > SCR_W - 110) off++;
		text(44, text_y_center(62, 76, 1.2f), col_fg(), 1.2f, shown + off);
		int cw = twidth(1.2f, shown + off);
		vita2d_draw_rectangle(46 + cw, 62 + 18, 2, 40, col_acc());

		unsigned int panel = g_night ? col_card() : col_border();
		unsigned int keyL = g_night ? col_pill() : col_card();
		unsigned int keyS = g_night ? col_surf() : mix_col(col_border(), col_dim(), 96);
		unsigned int shadow = g_night ? RGBA8(0, 0, 0, 110) : RGBA8(0, 0, 0, 40);
		rrect(6, 152, SCR_W - 12, 346, 22, panel);
		for (int i = 0; i < nk; i++) {
			Key *k = &keys[i];
			int cxk = k->x + k->w / 2, cyk = k->y + k->h / 2;
			int special = k->code < 0, isGo = k->code == K_GO;
			unsigned int fill = isGo ? col_acc() : (special ? keyS : keyL);
			unsigned int fg = isGo ? col_on_acc() : col_fg();
			rrect(k->x, k->y + 2, k->w, k->h, 9, shadow);
			if (i == sel) rrect_border2(k->x, k->y, k->w, k->h, 9, isGo ? col_fg() : col_acc(), isGo ? col_acc() : col_sel());
			else rrect(k->x, k->y, k->w, k->h, 9, fill);
			if (k->code == K_SHIFT) osk_icon_shift(cxk, cyk, shift, shift ? col_acc() : fg);
			else if (k->code == K_DEL) osk_icon_backspace(cxk, cyk, fg);
			else if (k->code < 0) {
				const char *lbl = k->code == K_SYM ? (layer ? "ABC" : "?123") : k->code == K_SPACE ? "space" : k->code == K_CLEAR ? "Clear" : act;
				float sc = k->code == K_GO ? 1.02f : 0.98f;
				if (k->code == K_GO) text_b(cxk - twidth_b(sc, lbl) / 2, text_y_center(k->y, k->h, sc), fg, sc, lbl);
				else text(cxk - twidth(sc, lbl) / 2, text_y_center(k->y, k->h, sc), fg, sc, lbl);
			} else {
				char l[4]; char ch = k->code;
				if (shift && !layer) {
					if (isalpha((unsigned char)ch)) ch = toupper((unsigned char)ch);
					else if (ch >= '0' && ch <= '9') ch = shifted[ch == '0' ? 9 : ch - '1'];
				}
				l[0] = ch; l[1] = 0;
				text(cxk - twidth(1.3f, l) / 2, text_y_center(k->y, k->h, 1.3f), fg, 1.3f, l);
			}
		}
		char kh[160];
		snprintf(kh, sizeof kh, "{O} Cancel   {M} %s   {R} ?123   {L} Shift   {T} Space   {S} Delete   {X} Type", act);
		draw_hint(24, SCR_H - 9, col_dim(), 0.78f, kh);
		end_frame();
	}
	g_flushInput = 1;
	if (result == 1) snprintf(out, outsz, "%s", buf);
	return result == 1;
}

static int ime_input(const char *title, const char *init, char *out, int outsz) { return osk_input(title, init, out, outsz); }

// ---- Text Utils
static int ci_find(const char *h, const char *needle_lc)
{
	int nl = strlen(needle_lc);
	if (!nl) return 1;
	for (; *h; h++) {
		int i = 0;
		while (i < nl && h[i] && tolower((unsigned char)h[i]) == needle_lc[i]) i++;
		if (i == nl) return 1;
	}
	return 0;
}
static void lower_str(char *s) { for (; *s; s++) *s = tolower((unsigned char)*s); }

// ---- Bible Loader
static void bible_free(Bible *b) { free(b->buf); free(b->v); memset(b, 0, sizeof *b); }

static int bible_load(Bible *b, const Installed *in)
{
	bible_free(b);
	char path[200];
	snprintf(path, sizeof path, DATA_DIR "/%s", in->file);
	FILE *f = fopen(path, "rb");
	if (!f) return 0;
	fseek(f, 0, SEEK_END);
	long sz = ftell(f);
	fseek(f, 0, SEEK_SET);
	b->buf = malloc(sz + 1);
	if (!b->buf || fread(b->buf, 1, sz, f) != (size_t)sz) { fclose(f); bible_free(b); return 0; }
	fclose(f);
	b->buf[sz] = 0;
	int lines = 0;
	for (long i = 0; i < sz; i++) if (b->buf[i] == '\n') lines++;
	b->v = malloc(sizeof(Verse) * (lines + 1));
	if (!b->v) { bible_free(b); return 0; }
	char *p = b->buf;
	while (*p) {
		char *e = strchr(p, '\n');
		if (e) *e = 0;
		int bk, c, v, off = 0;
		if (*p != '#' && sscanf(p, "%d %d %d %n", &bk, &c, &v, &off) >= 3 && bk >= 1 && bk <= 73 && c >= 1 && c <= 151) {
			Verse *vs = &b->v[b->n];
			vs->b = bk; vs->c = c; vs->v = v; vs->t = p + off;
			if (b->chCount[bk][c] == 0) b->chStart[bk][c] = b->n;
			b->chCount[bk][c]++;
			if (c > b->nCh[bk]) b->nCh[bk] = c;
			b->n++;
		}
		if (!e) break;
		p = e + 1;
	}
	snprintf(b->file, sizeof b->file, "%s", in->file);
	snprintf(b->lang, sizeof b->lang, "%s", in->lang);
	snprintf(b->ver, sizeof b->ver, "%s", in->ver);
	snprintf(b->status, sizeof b->status, "%s", in->status);
	return b->n > 0;
}

static const Verse *bible_verse(const Bible *b, int bk, int c, int v)
{
	if (bk < 1 || bk > 73 || c < 1 || c > 151) return NULL;
	for (int i = 0; i < b->chCount[bk][c]; i++) {
		const Verse *x = &b->v[b->chStart[bk][c] + i];
		if (x->v == v) return x;
	}
	return NULL;
}

static void scan_installed(void)
{
	g_ninst = 0;
	sceIoMkdir("ux0:data", 0777);
	sceIoMkdir(DATA_DIR, 0777);
	SceUID d = sceIoDopen(DATA_DIR);
	if (d < 0) return;
	SceIoDirent e;
	memset(&e, 0, sizeof e);
	while (sceIoDread(d, &e) > 0 && g_ninst < 96) {
		int n = strlen(e.d_name);
		if (n > 4 && !strcmp(e.d_name + n - 4, ".txt") &&
			strcmp(e.d_name, "state.txt") && strcmp(e.d_name, "marks.txt") &&
			strcmp(e.d_name, "source.txt") && strcmp(e.d_name, "notes.txt") &&
			strcmp(e.d_name, "custom_sources.txt") && strcmp(e.d_name, "clipboard.txt") &&
			strcmp(e.d_name, "guide_notes.txt") && n < 95) {
			Installed *in = &g_inst[g_ninst];
			memset(in, 0, sizeof *in);
			snprintf(in->file, sizeof in->file, "%s", e.d_name);
			char path[200], line[200];
			snprintf(path, sizeof path, DATA_DIR "/%s", e.d_name);
			FILE *f = fopen(path, "r");
			if (!f) { memset(&e, 0, sizeof e); continue; }
			if (fgets(line, sizeof line, f) && line[0] == '#') {
				line[strcspn(line, "\r\n")] = 0;
				char *a = line + 1, *b = strchr(a, '\t'), *c = NULL;
				if (b) {
					*b++ = 0; c = strchr(b, '\t'); if (c) *c++ = 0;
					snprintf(in->lang, sizeof in->lang, "%s", a);
					snprintf(in->ver, sizeof in->ver, "%s", b);
					snprintf(in->status, sizeof in->status, "%s", c ? c : "");
					g_ninst++;
				}
			}
			fclose(f);
		}
		memset(&e, 0, sizeof e);
	}
	sceIoDclose(d);
}

static int find_installed(const char *file)
{
	for (int i = 0; i < g_ninst; i++) if (!strcmp(g_inst[i].file, file)) return i;
	return -1;
}

static int set_primary(int idx)
{
	if (idx < 0 || idx >= g_ninst || !bible_load(&g_bib[0], &g_inst[idx])) return 0;
	g_prim = idx;
	if (g_book < 1 || g_book > 73) g_book = 1;
	if (g_bib[0].nCh[g_book] == 0) { g_book = 1; g_chap = 1; }
	if (g_chap > g_bib[0].nCh[g_book]) g_chap = 1;
	return 1;
}

static int set_compare(int idx)
{
	if (idx < 0 || idx == g_prim || idx >= g_ninst) { bible_free(&g_bib[1]); g_cmp = -1; return 0; }
	if (!bible_load(&g_bib[1], &g_inst[idx])) { g_cmp = -1; return 0; }
	g_cmp = idx;
	return 1;
}

// ---- Reader Layout
static Word *g_words; static int g_nwords, g_capWords;
static int *g_lineWs, *g_lineWn, g_capLW;

static int line_h(void) { return (int)(SIZES[g_sizeIdx] * 24.0f + 4.0f); }
static float view_h(void) { return SCR_H - HEADER_H - FOOTER_H; }
static int text_w(void) { return g_layout == 2 ? 420 : (SCR_W - 88); }
static int col_x(int c) { return g_layout == 2 ? (c ? SCR_W / 2 + 26 : 34) : 44; }
static int ncols(void) { return g_layout == 2 ? 2 : 1; }
static int lpp(void) { int n = ((int)view_h() - (g_layout ? 40 : 0) - 10) / line_h(); return n < 1 ? 1 : n; }

static int push_line(const char *s, int len, int verse, int vown, int style)
{
	if (g_nlines == g_capLines) {
		g_capLines = g_capLines ? g_capLines * 2 : 512;
		g_lines = realloc(g_lines, sizeof(Line) * g_capLines);
	}
	if (g_nlines >= g_capLW) {
		g_capLW = g_capLines > g_capLW ? g_capLines : g_capLW + 128;
		g_lineWs = realloc(g_lineWs, sizeof(int) * g_capLW);
		g_lineWn = realloc(g_lineWn, sizeof(int) * g_capLW);
	}
	int li = g_nlines++;
	g_lines[li] = (Line){s, len, verse, vown, style, 0, 0};
	g_lineWs[li] = g_nwords;
	g_lineWn[li] = 0;
	return li;
}

static void push_word(int li, const char *s, int len, int verse, int x, int w, int sup, int style)
{
	if (g_nwords == g_capWords) {
		g_capWords = g_capWords ? g_capWords * 2 : 1024;
		g_words = realloc(g_words, sizeof(Word) * g_capWords);
	}
	g_words[g_nwords++] = (Word){s, li, len, verse, x, w, (unsigned char)sup, (unsigned char)style};
	g_lineWn[li]++;
}

static int ends_sentence(const char *t)
{
	int n = strlen(t);
	while (n > 0 && (t[n - 1] == ' ' || t[n - 1] == '"' || t[n - 1] == '\'' || t[n - 1] == ')')) n--;
	if (n <= 0) return 0;
	char ch = t[n - 1];
	return ch == '.' || ch == '!' || ch == '?';
}

static float cmp_scale(float scale)
{
	float s2 = scale - (1.0f / 18.0f);
	return s2 < 0.6f ? 0.6f : s2;
}

static int is_break_script_cp(unsigned int cp)
{
	return (cp >= 0x3000 && cp <= 0x9FFF) || (cp >= 0xF900 && cp <= 0xFAFF) ||
	       (cp >= 0xFF00 && cp <= 0xFFEF) || (cp >= 0x0E00 && cp <= 0x0E7F) ||
	       (cp >= 0x1000 && cp <= 0x109F) || (cp >= 0x1780 && cp <= 0x17FF);
}

static int is_cjk_no_start_punct(unsigned int cp)
{
	switch (cp) {
		case 0x3001: case 0x3002: case 0x3009: case 0x300B: case 0x300D: case 0x300F:
		case 0x3011: case 0x3015: case 0xFF01: case 0xFF09: case 0xFF0C: case 0xFF0E:
		case 0xFF1A: case 0xFF1B: case 0xFF1F: case 0xFF3D: case 0xFF5D:
		case 0x2019: case 0x201D:
		case '.': case ',': case '!': case '?': case ':': case ';': case ')':
			return 1;
		default: return 0;
	}
}

static int next_wrap_tok(const char *s, int *outIsBreakScript)
{
	if (!s || !*s) { *outIsBreakScript = 0; return 0; }
	unsigned int cp = 0;
	int step = utf8_decode_one(s, &cp);
	if (is_break_script_cp(cp)) {
		int len = step;
		while (s[len] && len < 64) {
			unsigned int ncp = 0;
			int nstep = utf8_decode_one(s + len, &ncp);
			if (is_combining_mark(ncp) || is_cjk_no_start_punct(ncp)) len += nstep;
			else break;
		}
		*outIsBreakScript = 1;
		return len;
	}
	int len = step;
	while (s[len] && s[len] != ' ') {
		unsigned int ncp = 0;
		int nstep = utf8_decode_one(s + len, &ncp);
		if (is_break_script_cp(ncp)) break;
		len += nstep;
	}
	*outIsBreakScript = 0;
	return len;
}

static void wrap_tokens(const char *p, int verse, int style, float scale, int maxw, int *curLine, int *curX, int newLineStart, int addSup)
{
	char buf[512];
	float useScale = (style == 1) ? cmp_scale(scale) : scale;
	float supScale = useScale * 0.62f;
	if (supScale < 0.58f) supScale = 0.58f;
	int spW = twidth_serif(useScale, " ", g_bold);
	if (spW < 4) spW = (int)(useScale * 5.0f + 0.5f);
	int verseGap = spW + 5;
	int supGap = 3;
	int brkW = (int)(scale_to_px(useScale) * 0.48f + 0.5f);
	if (brkW < 6) brkW = 6;

	const char *s = p;
	while (*s == ' ') s++;
	int firstIsBrk = 0;
	int firstLen = next_wrap_tok(s, &firstIsBrk);
	if (firstLen > (int)sizeof(buf) - 1) firstLen = sizeof(buf) - 1;
	memcpy(buf, s, firstLen); buf[firstLen] = 0;
	int w0 = firstLen > 0 ? twidth_serif(useScale, buf, g_bold) : 0;

	int supW = 0;
	const char *supTxt = (verse >= 0 && verse < 256) ? g_supStr[verse] : "1";
	if (addSup) supW = twidth(supScale, supTxt);

	if (newLineStart || *curLine < 0) {
		*curLine = push_line("", 0, addSup ? verse : 0, verse, style);
		*curX = 0;
	} else if (*curX > 0) {
		int need = verseGap + (addSup ? supW + supGap : 0) + (style == 1 ? brkW + spW : 0) + w0;
		if (*curX + need > maxw) {
			*curLine = push_line("", 0, addSup ? verse : 0, verse, style);
			*curX = 0;
		} else {
			*curX += verseGap;
			if (g_lines[*curLine].verse == 0 && addSup) g_lines[*curLine].verse = verse;
		}
	}

	if (addSup) {
		push_word(*curLine, supTxt, strlen(supTxt), verse, *curX, supW, 1, style);
		*curX += supW + supGap;
	}

	int afterSup = addSup;
	if (style == 1 && *s) {
		push_word(*curLine, "", 0, verse, *curX, brkW, 2, style);
		*curX += brkW + spW;
		afterSup = 1;
	}

	if (!*s && !addSup) return;
	int wantSpace = 0;
	while (*s) {
		int isBrk = 0;
		int len = next_wrap_tok(s, &isBrk);
		if (len <= 0) break;
		while (len > 0) {
			int chunk = len > (int)sizeof(buf) - 1 ? (int)sizeof(buf) - 1 : len;
			memcpy(buf, s, chunk); buf[chunk] = 0;
			int ww = twidth_serif(useScale, buf, g_bold);
			if (ww > maxw) {
				while (chunk > 1 && ww > maxw) {
					chunk--;
					while (chunk > 1 && ((unsigned char)buf[chunk] & 0xC0) == 0x80) chunk--;
					buf[chunk] = 0;
					ww = twidth_serif(useScale, buf, g_bold);
				}
			}
			int gap = (!afterSup && *curX > 0 && wantSpace) ? spW : 0;
			if (*curX > 0 && *curX + gap + ww > maxw) {
				*curLine = push_line("", 0, 0, verse, style);
				*curX = 0;
				gap = 0;
			}
			*curX += gap;
			int merged = 0;
			if (isBrk && gap == 0 && g_nwords > 0) {
				Word *pw = &g_words[g_nwords - 1];
				if (pw->line == *curLine && pw->verse == verse && pw->sup == 0 &&
				    pw->style == style && pw->s + pw->len == s && pw->len + chunk < 480) {
					pw->len += chunk;
					pw->w += ww;
					merged = 1;
				}
			}
			if (!merged) push_word(*curLine, s, chunk, verse, *curX, ww, 0, style);
			*curX += ww;
			afterSup = 0;
			wantSpace = 0;
			s += chunk;
			len -= chunk;
		}
		int hadSp = 0;
		while (*s == ' ') { s++; hadSp = 1; }
		wantSpace = hadSp;
	}
	if (style == 1) {
		if (*curX > 0 && *curX + spW + brkW > maxw) {
			*curLine = push_line("", 0, 0, verse, style);
			*curX = 0;
		} else if (*curX > 0) {
			*curX += spW;
		}
		push_word(*curLine, "", 0, verse, *curX, brkW, 3, style);
		*curX += brkW;
	}
}

static char g_chapTitle[96];

typedef struct {
	int b, c, prim, cmp, layout, size, bold, nlines, capLines, nwords, capWords, capLW;
	char title[96];
	Line *lines; Word *words; int *lineWs, *lineWn;
} ChapCache;
static ChapCache g_pre[2];
static int g_wb, g_wc;

static int adj_chap(int dir, int *ob, int *oc)
{
	if (dir > 0) {
		if (g_chap < g_bib[0].nCh[g_book]) { *ob = g_book; *oc = g_chap + 1; return 1; }
		if (g_book < 73 && g_bib[0].nCh[g_book + 1]) { *ob = g_book + 1; *oc = 1; return 1; }
	} else {
		if (g_chap > 1) { *ob = g_book; *oc = g_chap - 1; return 1; }
		if (g_book > 1 && g_bib[0].nCh[g_book - 1]) { *ob = g_book - 1; *oc = g_bib[0].nCh[g_book - 1]; return 1; }
	}
	return 0;
}

static void swap_cache(ChapCache *cc)
{
	Line *tl = g_lines; int tnl = g_nlines, tcl = g_capLines;
	Word *tw = g_words; int tnw = g_nwords, tcw = g_capWords;
	int *tws = g_lineWs, *twn = g_lineWn, tclw = g_capLW;
	g_lines = cc->lines; g_nlines = cc->nlines; g_capLines = cc->capLines;
	g_words = cc->words; g_nwords = cc->nwords; g_capWords = cc->capWords;
	g_lineWs = cc->lineWs; g_lineWn = cc->lineWn; g_capLW = cc->capLW;
	snprintf(g_chapTitle, sizeof g_chapTitle, "%s", cc->title);
	if (g_nlines > 0 && g_lines[0].style == 2) g_lines[0].s = g_chapTitle;
	cc->lines = tl; cc->nlines = tnl; cc->capLines = tcl;
	cc->words = tw; cc->nwords = tnw; cc->capWords = tcw;
	cc->lineWs = tws; cc->lineWn = twn; cc->capLW = tclw;
}

static void wrap_one(int b, int c)
{
	Bible *a = &g_bib[0];
	float scale = SIZES[g_sizeIdx];
	int maxw = text_w();
	g_nlines = 0;
	g_nwords = 0;
	snprintf(g_chapTitle, sizeof g_chapTitle, "%s %d", book_name(b), c);
	{ int tl = push_line(g_chapTitle, strlen(g_chapTitle), 0, 0, 2); g_lines[tl].tb = (short)b; g_lines[tl].tc = (short)c; }
	push_line("", 0, 0, 1, 3);
	g_wb = b; g_wc = c;

	int n = a->chCount[b][c], st = a->chStart[b][c];
	int curLine = -1, curX = 0, paraVerses = 0, paraChars = 0, prevEnd = 0;
	int isPoetry = (b == 19 || b == 20 || b == 22);
	for (int i = 0; i < n; i++) {
		const Verse *v = &a->v[st + i];
		if (g_cmp >= 0) {
			wrap_tokens(v->t, v->v, 0, scale, maxw, &curLine, &curX, 1, 1);
			const Verse *w = bible_verse(&g_bib[1], b, c, v->v);
			if (w) {
				int cmpLine = -1, cmpX = 0;
				wrap_tokens(w->t, v->v, 1, scale, maxw, &cmpLine, &cmpX, 1, 0);
			}
		} else {
			int wantBreak = 0;
			if (i > 0 && (n - i >= 2 || paraVerses >= 6)) {
				if (isPoetry) wantBreak = (paraVerses >= 3 || (paraVerses >= 2 && paraChars >= 220));
				else wantBreak = (paraVerses >= 5 || (paraVerses >= 3 && paraChars >= 360 && prevEnd));
			}
			if (wantBreak) {
				push_line("", 0, 0, v->v, 3);
				curLine = -1; curX = 0; paraVerses = 0; paraChars = 0;
			}
			wrap_tokens(v->t, v->v, 0, scale, maxw, &curLine, &curX, curLine < 0, 1);
			paraVerses++;
			paraChars += strlen(v->t);
			prevEnd = ends_sentence(v->t);
		}
	}
	for (int li = 2; li < g_nlines; li++) {
		int ws = g_lineWs[li], wn = g_lineWn[li], isRtl = 0;
		for (int k = 0; k < wn; k++) {
			if (!g_words[ws + k].sup && has_rtl_utf8_n(g_words[ws + k].s, g_words[ws + k].len)) {
				isRtl = 1;
				break;
			}
		}
		if (isRtl) {
			for (int k = 0; k < wn; k++) {
				g_words[ws + k].x = maxw - (g_words[ws + k].x + g_words[ws + k].w);
			}
		}
	}
}

static int cache_ok(const ChapCache *cc, int b, int c)
{
	return cc->nlines > 0 && cc->b == b && cc->c == c && cc->prim == g_prim && cc->cmp == g_cmp && cc->layout == g_layout && cc->size == g_sizeIdx && cc->bold == g_bold;
}

static void preload_slot(int slot, int b, int c)
{
	if (cache_ok(&g_pre[slot], b, c)) return;
	int swb = g_wb, swc = g_wc;
	ChapCache cur = {0};
	swap_cache(&cur);
	swap_cache(&g_pre[slot]);
	wrap_one(b, c);
	snprintf(g_pre[slot].title, sizeof g_pre[slot].title, "%s", g_chapTitle);
	g_pre[slot].b = b; g_pre[slot].c = c; g_pre[slot].prim = g_prim; g_pre[slot].cmp = g_cmp; g_pre[slot].layout = g_layout; g_pre[slot].size = g_sizeIdx; g_pre[slot].bold = g_bold;
	swap_cache(&g_pre[slot]);
	swap_cache(&cur);
	g_wb = swb; g_wc = swc;
}

static void wrap_chapter(void)
{
	if (g_prim < 0) return;
	int hit = -1;
	for (int s = 0; s < 2; s++) if (cache_ok(&g_pre[s], g_book, g_chap)) { hit = s; break; }
	if (hit >= 0) {
		int ob = g_wb, oc = g_wc, keep = (g_nlines > 0 && ob > 0);
		swap_cache(&g_pre[hit]);
		g_wb = g_book; g_wc = g_chap;
		if (keep) {

			ChapCache *o = &g_pre[hit];
			o->b = ob; o->c = oc; o->prim = g_prim; o->cmp = g_cmp; o->layout = g_layout; o->size = g_sizeIdx; o->bold = g_bold;
			snprintf(o->title, sizeof o->title, "%s %d", book_name(ob), oc);
			ChapCache t = g_pre[0]; g_pre[0] = g_pre[1]; g_pre[1] = t;
		} else g_pre[hit].nlines = 0;
	}
	else wrap_one(g_book, g_chap);
	g_selActive = 0;
	int pb, pc, nb, nc;
	if (adj_chap(-1, &pb, &pc)) preload_slot(0, pb, pc);
	if (adj_chap(1, &nb, &nc)) preload_slot(1, nb, nc);
}

#define SCROLL_CHAP_GAP 1
static float max_scroll(void)
{
	float total = g_nlines * line_h() + 20;
	return total > view_h() ? total - view_h() : 0;
}
static void sync_scroll_chapter(void)
{
	if (g_layout != 0 || g_prim < 0) return;
	int lh = line_h();
	if (lh <= 0) return;
	for (int guard = 0; guard < 16; guard++) {
		float stepH = (float)(g_nlines + SCROLL_CHAP_GAP) * lh;
		int ab, ac;
		if (g_scroll >= stepH && adj_chap(1, &ab, &ac)) {
			g_scroll -= stepH;
			g_book = ab; g_chap = ac; g_cur = 1;
			wrap_chapter();
		} else if (g_scroll < 0.0f && adj_chap(-1, &ab, &ac)) {
			g_book = ab; g_chap = ac;
			wrap_chapter();
			int nc = g_bib[0].chCount[g_book][g_chap], st = g_bib[0].chStart[g_book][g_chap];
			g_cur = nc > 0 ? g_bib[0].v[st + nc - 1].v : 1;
			g_scroll += (float)(g_nlines + SCROLL_CHAP_GAP) * lh;
		} else {
			break;
		}
	}
}
static void clamp_scroll(void)
{
	if (g_layout == 0) {
		sync_scroll_chapter();
		int ab, ac;
		if (g_scroll < 0.0f && !adj_chap(-1, &ab, &ac)) g_scroll = 0.0f;
		float ms = max_scroll();
		if (g_scroll > ms && !adj_chap(1, &ab, &ac)) g_scroll = ms;
		return;
	}
	if (g_scroll > max_scroll()) g_scroll = max_scroll();
	if (g_scroll < 0) g_scroll = 0;
}
static int npages(void) { int N = lpp(), p = (g_nlines + N - 1) / N; return p < 1 ? 1 : p; }
static int page_step(void) { return g_layout == 2 ? 2 : 1; }
static int eoff(void) { return g_layout == 2 ? (g_off & 1) : 0; }

static int first_spread(void) { return g_layout == 2 ? -eoff() : 0; }
static int last_spread(void) { int np = npages(); return ((np - 1 + eoff()) & 1) == 0 ? np - 1 : np - 2; }
static int sep_page(void) { return g_layout == 2 ? last_spread() : (npages() - 1); }
static void clamp_page(void)
{
	int sp = sep_page(), fp = first_spread();
	if (g_page > sp) g_page = sp;
	if (g_page < fp) g_page = fp;
}

static int is_mark(char kind, int b, int c, int v)
{
	for (int i = g_nmarks - 1; i >= 0; i--) {
		int v2 = g_marks[i].v2 >= g_marks[i].v ? g_marks[i].v2 : g_marks[i].v;
		if (g_marks[i].kind == kind && g_marks[i].b == b && g_marks[i].c == c && v >= g_marks[i].v && v <= v2) return i + 1;
	}
	return 0;
}
static int is_mark_range(char kind, int b, int c, int v1, int v2)
{
	for (int i = g_nmarks - 1; i >= 0; i--) {
		int mv2 = g_marks[i].v2 >= g_marks[i].v ? g_marks[i].v2 : g_marks[i].v;
		if (g_marks[i].kind == kind && g_marks[i].b == b && g_marks[i].c == c && g_marks[i].v == v1 && mv2 == v2) return i + 1;
	}
	return 0;
}
static void toggle_mark(char kind, int b, int c, int v)
{
	int m = is_mark(kind, b, c, v);
	if (kind == 'H' && m) {
		if (++g_marks[m - 1].col <= 4) { save_all(); return; }
		g_marks[m - 1] = g_marks[--g_nmarks];
		save_all();
		return;
	}
	if (m) { g_marks[m - 1] = g_marks[--g_nmarks]; save_all(); return; }
	if (g_nmarks < (int)(sizeof g_marks / sizeof g_marks[0])) {
		g_marks[g_nmarks++] = (Mark){kind, (short)b, (short)c, (short)v, (short)v, 1, now_local()};
		save_all();
	}
}
static int hl_col(int b, int c, int v) { int m = is_mark('H', b, c, v); return m ? g_marks[m - 1].col : 0; }
static unsigned int hl_rgb(int col)
{
	static const unsigned int day[5] = {0, RGBA8(0xFA, 0xEE, 0xB2, 255), RGBA8(0xCE, 0xED, 0xD2, 255), RGBA8(0xCE, 0xE2, 0xF8, 255), RGBA8(0xF8, 0xD4, 0xE0, 255)};
	static const unsigned int night[5] = {0, RGBA8(0x5E, 0x52, 0x20, 255), RGBA8(0x28, 0x52, 0x36, 255), RGBA8(0x28, 0x44, 0x66, 255), RGBA8(0x64, 0x2E, 0x44, 255)};
	return (g_night ? night : day)[col < 1 || col > 4 ? 1 : col];
}

static unsigned int card_pal(int i)
{
	static const unsigned int day[6] = {RGBA8(0xF9, 0xC9, 0xA6, 255), RGBA8(0xBF, 0xE3, 0xD8, 255), RGBA8(0xF8, 0xC2, 0xBC, 255), RGBA8(0xBA, 0xD3, 0xE8, 255), RGBA8(0xE9, 0xDF, 0xCB, 255), RGBA8(0xD6, 0xC5, 0xE5, 255)};
	static const unsigned int night[6] = {RGBA8(0x5C, 0x3B, 0x28, 255), RGBA8(0x2A, 0x4F, 0x46, 255), RGBA8(0x5C, 0x34, 0x31, 255), RGBA8(0x2B, 0x44, 0x58, 255), RGBA8(0x4A, 0x43, 0x32, 255), RGBA8(0x40, 0x33, 0x4F, 255)};
	return (g_night ? night : day)[((i % 6) + 6) % 6];
}

static int note_find(int b, int c, int v)
{
	for (int i = 0; i < g_nnotes; i++) if (g_notes[i].b == b && g_notes[i].c == c && g_notes[i].v == v) return i;
	return -1;
}
static void note_set(int b, int c, int v, const char *t)
{
	int i = note_find(b, c, v);
	if (!t[0]) { if (i >= 0) { g_notes[i] = g_notes[--g_nnotes]; save_all(); } return; }
	if (i < 0) {
		if (g_nnotes >= (int)(sizeof g_notes / sizeof g_notes[0])) return;
		i = g_nnotes++; g_notes[i].b = b; g_notes[i].c = c; g_notes[i].v = v;
	}
	snprintf(g_notes[i].t, sizeof g_notes[i].t, "%s", t);
	save_all();
}
static void remove_item(int kind, int b, int c, int v, int v2)
{
	if (kind == 2) { note_set(b, c, v, ""); return; }
	char mk = kind == 0 ? 'B' : 'H';
	int m = is_mark_range(mk, b, c, v, v2 >= v ? v2 : v);
	if (!m) m = is_mark(mk, b, c, v);
	if (m) { g_marks[m - 1] = g_marks[--g_nmarks]; save_all(); }
}

static void toast(const char *m) { snprintf(g_toast, sizeof g_toast, "%s", m); g_toastT = 100; }

static int verse_first_line(int v)
{
	for (int i = 0; i < g_nwords; i++)
		if (g_words[i].verse == v && g_words[i].style == 0) return g_words[i].line;
	for (int i = 0; i < g_nlines; i++) if (g_lines[i].vown == v) return i;
	return -1;
}
static int verse_last_line(int v)
{
	int last = -1;
	for (int i = 0; i < g_nwords; i++) if (g_words[i].verse == v) last = g_words[i].line;
	return last;
}
static int page_first_verse(int page)
{
	int N = lpp(), start = page * N;
	if (start < 0) start = 0;
	for (int li = start; li < g_nlines && li < start + N; li++) {
		if (g_lineWn && g_lineWn[li] > 0) return g_words[g_lineWs[li]].verse;
		if (g_lines[li].vown > 0) return g_lines[li].vown;
	}
	return 1;
}
static void goto_cur_page(void)
{
	int i = verse_first_line(g_cur);
	if (i < 0) i = 0;
	g_page = i / lpp();
	if (g_layout == 2 && ((g_page + eoff()) & 1)) g_page--;
	clamp_page();
}

static void set_cur_for_arrival(int dir)
{
	int p = g_page;
	if (g_layout == 2) {

		if (dir < 0 && g_page + 1 < npages()) p = g_page + 1;
		if (p < 0) p = 0;
		if (p >= npages()) p = npages() - 1;
	}
	if (p >= 0 && p < npages()) g_cur = page_first_verse(p);
}
static int line_first_verse(int li)
{
	if (li < 0 || li >= g_nlines) return 0;
	if (g_lineWn && g_lineWn[li] > 0) { int v = g_words[g_lineWs[li]].verse; if (v > 0) return v; }
	return g_lines[li].vown;
}
static int line_has_verse(int li, int v)
{
	if (li < 0 || li >= g_nlines) return 0;
	if (g_lineWn) for (int k = 0; k < g_lineWn[li]; k++) if (g_words[g_lineWs[li] + k].verse == v) return 1;
	return g_lines[li].vown == v;
}

static int verse_side(int v)
{
	int N = lpp();
	for (int c = 0; c < ncols(); c++) {
		int pg = g_page + c;
		if (pg < 0 || pg >= npages()) continue;
		for (int r = 0; r < N; r++) {
			int li = pg * N + r;
			if (li >= g_nlines) break;
			if (line_has_verse(li, v)) return c;
		}
	}
	return -1;
}

static int verse_on_other_page(int fromCol, int toCol)
{
	int N = lpp(), pf = g_page + fromCol, pt = g_page + toCol, r0 = 0;
	if (pt < 0 || pt >= npages()) return 0;
	for (int r = 0; r < N; r++) { int li = pf * N + r; if (li >= g_nlines) break; if (line_has_verse(li, g_cur)) { r0 = r; break; } }
	for (int r = r0; r < N; r++) { int v = line_first_verse(pt * N + r); if (v > 0 && v != g_cur) return v; }
	for (int r = r0 - 1; r >= 0; r--) { int v = line_first_verse(pt * N + r); if (v > 0 && v != g_cur) return v; }
	return 0;
}
static void ensure_visible(void)
{
	if (g_layout) {
		int i = verse_first_line(g_cur);
		if (i >= 0) { int pg = i / lpp(); if (pg >= g_page && pg < g_page + ncols()) return; }
		goto_cur_page();
		return;
	}
	int first = verse_first_line(g_cur);
	if (first < 0) return;
	int last = verse_last_line(g_cur);
	if (last < first) last = first;
	int lh = line_h();
	float top = first * lh, bottom = (last + 1) * lh + 20;
	if (top < g_scroll) g_scroll = top;
	if (bottom > g_scroll + view_h()) g_scroll = bottom - view_h();
	clamp_scroll();
}
static void begin_flip(int dir);
static int col_owner(int col);
static int cur_row_on(int pg);
static int cross_to_col(int toCol, int fromRow);
static int step_chapter(int dir);
static void move_verse(int dir)
{
	Bible *a = &g_bib[0];
	int n = a->chCount[g_book][g_chap], st = a->chStart[g_book][g_chap];
	if (n <= 0) return;
	int curIdx = 0;
	for (int i = 0; i < n; i++) if (a->v[st + i].v == g_cur) { curIdx = i; break; }
	int nxt = curIdx + dir;
	if (g_layout != 0) {
		if (nxt >= n) {
			int ab, ac;
			if (g_layout == 2 && col_owner(1) == 1 && cross_to_col(1, 0)) return;
			if (adj_chap(1, &ab, &ac)) begin_flip(1);
			return;
		}
		if (nxt < 0) {
			int ab, ac;
			if (g_layout == 2 && col_owner(0) == -1 && step_chapter(-1)) {
				int nc = g_bib[0].chCount[g_book][g_chap], nst = g_bib[0].chStart[g_book][g_chap];
				if (nc > 0) g_cur = g_bib[0].v[nst + nc - 1].v;
				return;
			}
			if (adj_chap(-1, &ab, &ac)) begin_flip(-1);
			return;
		}
		int nxtV = a->v[st + nxt].v;
		int li = verse_first_line(nxtV);
		if (li >= 0) {
			int pg = li / lpp();
			if (dir > 0 && pg >= g_page + ncols()) { begin_flip(1); return; }
			if (dir < 0 && pg < g_page) { begin_flip(-1); return; }
		}
		g_cur = nxtV;
		return;
	}
	if (nxt >= n) {
		int ab, ac;
		if (adj_chap(1, &ab, &ac)) {
			g_scroll -= (float)(g_nlines + SCROLL_CHAP_GAP) * line_h();
			if (g_scroll < 0.0f) g_scroll = 0.0f;
			g_book = ab; g_chap = ac; g_cur = 1;
			wrap_chapter();
			ensure_visible();
			return;
		}
		nxt = n - 1;
	} else if (nxt < 0) {
		int ab, ac;
		if (adj_chap(-1, &ab, &ac)) {
			g_book = ab; g_chap = ac;
			wrap_chapter();
			int nc2 = a->chCount[g_book][g_chap], st2 = a->chStart[g_book][g_chap];
			g_cur = nc2 > 0 ? a->v[st2 + nc2 - 1].v : 1;
			g_scroll = max_scroll();
			ensure_visible();
			return;
		}
		nxt = 0;
	}
	g_cur = a->v[st + nxt].v;
	ensure_visible();
}

static void relayout(void)
{
	if (g_layout != 2) g_off = 0;
	wrap_chapter();
	g_dragX = 0;
	g_verseBar = 0;
	if (g_layout == 0) {
		int i = verse_first_line(g_cur);
		g_scroll = i > 0 ? i * line_h() : 0;
		clamp_scroll();
	} else goto_cur_page();
}

static void open_chapter_ex(int b, int c, int verse, int lastPage)
{
	g_verseBar = 0;
	g_lastRead = now_local();
	g_book = b; g_chap = c;
	g_cur = verse > 0 ? verse : 1;
	g_scroll = 0; g_page = 0; g_dragX = 0; g_off = 0;
	wrap_chapter();
	if (verse_first_line(g_cur) < 0) g_cur = page_first_verse(0);
	if (lastPage && g_layout) {
		g_page = sep_page();
		set_cur_for_arrival(-1);
	} else if (g_cur > 1) ensure_visible();
	g_screen = S_READ;
}
static void open_chapter(int b, int c, int verse) { open_chapter_ex(b, c, verse, 0); }

// ---- Page Flip
static int g_animT, g_animFrames = 32, g_animDir, g_animCommit, g_animChapJump;
static float g_animFrom, g_animTo, g_swipeVel = 0.0f;
#define ANIM_FRAMES 32

static int col_owner(int col)
{
	if (g_layout != 2 || col < 0 || col > 1) return 0;
	int pg = g_page + col, ab, ac;
	if (pg < 0) return adj_chap(-1, &ab, &ac) ? -1 : 0;
	if (pg >= npages()) return adj_chap(1, &ab, &ac) ? 1 : 0;
	return 0;
}

static int step_chapter(int dir)
{
	int nb, nc;
	if (!adj_chap(dir, &nb, &nc)) return 0;
	int np = npages(), off = g_off, page = g_page;
	g_book = nb; g_chap = nc;
	wrap_chapter();
	if (dir > 0) { g_off = (off + np) & 1; g_page = page - np; }
	else { int np2 = npages(); g_off = (off + np2) & 1; g_page = page + np2; }
	g_selActive = 0; g_verseBar = 0;
	return 1;
}
static int cur_row_on(int pg)
{
	int N = lpp();
	for (int r = 0; r < N; r++) { int li = pg * N + r; if (li < 0) continue; if (li >= g_nlines) break; if (line_has_verse(li, g_cur)) return r; }
	return 0;
}
static int verse_near_row(int pg, int r0)
{
	int N = lpp();
	if (pg < 0 || pg >= npages()) return 0;
	for (int r = r0; r < N; r++) { int v = line_first_verse(pg * N + r); if (v > 0) return v; }
	for (int r = r0 - 1; r >= 0; r--) { int v = line_first_verse(pg * N + r); if (v > 0) return v; }
	return 0;
}

static int cross_to_col(int toCol, int fromRow)
{
	int o = col_owner(toCol);
	if (!o || !step_chapter(o)) return 0;
	int v = verse_near_row(g_page + toCol, fromRow);
	if (v <= 0) v = page_first_verse(g_page + toCol < 0 ? 0 : g_page + toCol);
	g_cur = v;
	return 1;
}

static void claim_col_at(int px, int py)
{
	if (g_layout != 2 || py < HEADER_H || py > SCR_H - FOOTER_H) return;
	int c = px >= SCR_W / 2 ? 1 : 0, o = col_owner(c);
	if (!o) return;
	if (step_chapter(o)) { int v = page_first_verse(g_page + c < 0 ? 0 : g_page + c); if (v > 0) g_cur = v; }
}

static void commit_flip(int dir)
{
	g_verseBar = 0;
	if (g_layout == 2) {
		int target = g_page + dir * 2, ob = g_book, oc = g_chap, ooff = g_off, opage = g_page, moved = 0, ok = 1;
		for (int guard = 0; guard < 8; guard++) {
			if (dir > 0 && target > sep_page()) {
				int np = npages(), off = g_off, nb, nc;
				if (!adj_chap(1, &nb, &nc)) { ok = 0; break; }
				g_book = nb; g_chap = nc; wrap_chapter(); moved = 1;
				g_off = (off + np) & 1; target -= np;
			} else if (dir < 0 && target < first_spread()) {
				int off = g_off, nb, nc;
				if (!adj_chap(-1, &nb, &nc)) { ok = 0; break; }
				g_book = nb; g_chap = nc; wrap_chapter(); moved = 1;
				int np2 = npages();
				g_off = (off + np2) & 1; target += np2;
			} else break;
		}
		if (!ok) {

			if (moved) { g_book = ob; g_chap = oc; wrap_chapter(); }
			g_off = ooff; g_page = opage;
			return;
		}
		g_page = target; g_selActive = 0; clamp_page();
		set_cur_for_arrival(dir);
		return;
	}
	int sp = sep_page(), st = page_step(), target = g_page + dir * st;
	if (target > sp) {
		if (g_chap < g_bib[0].nCh[g_book]) open_chapter_ex(g_book, g_chap + 1, 1, 0);
		else if (g_book < 73 && g_bib[0].nCh[g_book + 1]) open_chapter_ex(g_book + 1, 1, 1, 0);
	} else if (target < 0) {
		if (g_chap > 1) open_chapter_ex(g_book, g_chap - 1, 1, 1);
		else if (g_book > 1 && g_bib[0].nCh[g_book - 1]) open_chapter_ex(g_book - 1, g_bib[0].nCh[g_book - 1], 1, 1);
	} else {
		g_page = target; clamp_page();
		set_cur_for_arrival(dir);
	}
}

static void open_adjacent(int dir)
{
	int nb, nc;
	if (!adj_chap(dir, &nb, &nc)) return;
	if (g_layout != 2) { open_chapter(nb, nc, 1); return; }
	int np = npages(), off = g_off;
	g_verseBar = 0; g_selActive = 0;
	g_book = nb; g_chap = nc; g_cur = 1; g_scroll = 0; g_dragX = 0;
	wrap_chapter();
	g_off = dir > 0 ? ((off + np) & 1) : ((off + npages()) & 1);
	g_page = first_spread();
	g_cur = page_first_verse(0);
	g_screen = S_READ;
}
static void start_anim_ex(float from, float to, int dir, int commit, int frames)
{
	if (frames < 14) frames = 14;
	if (frames > 48) frames = 48;
	g_animActive = 1; g_animT = 0; g_animFrames = frames;
	g_animFrom = from; g_animTo = to; g_animDir = dir; g_animCommit = commit;
}
static void anim_finish_now(void)
{
	if (!g_animActive) return;
	int cj = g_animChapJump, cm = g_animCommit, dr = g_animDir;
	g_animActive = 0; g_dragX = 0; g_animChapJump = 0;
	if (cm) {
		if (cj) open_adjacent(dr);
		else commit_flip(dr);
	}
}
static float flip_span(void) { return g_layout == 2 ? (float)(SCR_W - 16) / 2.0f : (float)(SCR_W - 16); }
static void begin_flip(int dir)
{
	if (g_animActive || g_layout == 0) return;
	g_selActive = 0;
	g_verseBar = 0;
	float span = flip_span();
	start_anim_ex(g_dragX, -dir * span, dir, 1, ANIM_FRAMES);
}
static void begin_chap_flip(int dir)
{
	int ab, ac;
	if (!adj_chap(dir, &ab, &ac)) return;
	if (g_layout == 0) { open_adjacent(dir); return; }
	if (g_animActive) return;
	g_animChapJump = 1;
	begin_flip(dir);
}
static void anim_step(void)
{
	if (!g_animActive) return;
	g_animT++;
	float t = (float)g_animT / (float)g_animFrames;
	if (t > 1.0f) t = 1.0f;
	float u = 1.0f - t;
	float e = 1.0f - u * u * u;
	g_dragX = g_animFrom + (g_animTo - g_animFrom) * e;
	if (g_animT >= g_animFrames) anim_finish_now();
}

// ---- Hit Testing & Selection
static int line_pos(int li, int *tx, int *ytop)
{
	if (g_layout == 0) {
		*tx = col_x(0); *ytop = HEADER_H + 10 + li * line_h() - (int)g_scroll;
		return *ytop > HEADER_H - line_h() && *ytop < SCR_H - FOOTER_H;
	}
	int N = lpp(), c = li / N - g_page;
	if (li < 0 || c < 0 || c >= ncols()) return 0;
	*tx = col_x(c); *ytop = HEADER_H + 10 + (li % N) * line_h();
	return 1;
}
static int screen_line(int px, int py, int *tx)
{
	int lh = line_h();
	if (py < HEADER_H || py > SCR_H - FOOTER_H) return -1;
	if (g_layout == 0) {
		int li = (int)((py - HEADER_H - 10 + g_scroll) / lh);
		*tx = col_x(0);
		return (li >= 0 && li < g_nlines && py >= HEADER_H + 10) ? li : -1;
	}
	int c = (g_layout == 2 && px >= SCR_W / 2) ? 1 : 0, r = (py - HEADER_H - 10) / lh, N = lpp();
	if (py < HEADER_H + 10 || r >= N) return -1;
	int li = (g_page + c) * N + r;
	*tx = col_x(c);
	return (li >= 0 && li < g_nlines) ? li : -1;
}
static void word_rect(int li, const Word *w, int tx, int *x, int *wd)
{
	(void)li;
	*x = tx + w->x;
	*wd = w->w;
}
static int hit_word_any(int px, int py, int skipSup)
{
	int tx, li = screen_line(px, py, &tx);
	if (li < 0 || g_lineWn[li] == 0) return -1;
	int best = -1, bestDist = 1 << 30;
	for (int k = 0; k < g_lineWn[li]; k++) {
		int w = g_lineWs[li] + k;
		if (skipSup && g_words[w].sup) continue;
		int x = tx + g_words[w].x, wd = g_words[w].w;
		if (px >= x - 4 && px <= x + wd + 4) return w;
		int cx = x + wd / 2, d = abs(px - cx);
		if (d < bestDist) { bestDist = d; best = w; }
	}
	return best;
}
static int hit_word(int px, int py) { return hit_word_any(px, py, 1); }
static int hit_verse(int px, int py)
{
	int tx, li = screen_line(px, py, &tx);
	if (li < 0 || g_lineWn[li] == 0) return 0;
	int w = hit_word_any(px, py, 0);
	if (w >= 0 && g_words[w].verse > 0) return g_words[w].verse;
	return g_lines[li].vown;
}
static void sel_norm(int *lo, int *hi) { *lo = g_selA < g_selB ? g_selA : g_selB; *hi = g_selA < g_selB ? g_selB : g_selA; }
static int sel_verse(void) { int lo, hi; sel_norm(&lo, &hi); if (!g_nwords || lo < 0 || lo >= g_nwords) return g_cur; return g_words[lo].verse > 0 ? g_words[lo].verse : g_cur; }
static void sel_verse_range(int *v1, int *v2)
{
	int lo, hi, a = 0, b = 0;
	sel_norm(&lo, &hi);
	if (!g_nwords || lo < 0 || lo >= g_nwords) { *v1 = *v2 = g_cur; return; }
	if (hi >= g_nwords) hi = g_nwords - 1;
	for (int w = lo; w <= hi; w++) {
		int vv = g_words[w].verse;
		if (vv > 0) {
			if (!a || vv < a) a = vv;
			if (!b || vv > b) b = vv;
		}
	}
	if (!a) a = b = g_cur;
	*v1 = a; *v2 = b;
}
static int handle_pos(int which, int *hx, int *hy)
{
	int lo, hi;
	sel_norm(&lo, &hi);
	int idx = which ? hi : lo;
	if (!g_nwords || idx < 0 || idx >= g_nwords) return 0;
	const Word *x = &g_words[idx];
	int tx, ytop, wx, ww;
	if (!line_pos(x->line, &tx, &ytop)) return 0;
	word_rect(x->line, x, tx, &wx, &ww);
	*hx = which ? wx + ww : wx; *hy = ytop + line_h() + 8;
	return 1;
}

static int g_noteShow = 0;
static void note_edit_at(int b, int c, int v)
{
	char title[80], init[200] = "", out[200];
	snprintf(title, sizeof title, "Note: %s %d:%d", book_name(b), c, v);
	int ni = note_find(b, c, v);
	if (ni >= 0) snprintf(init, sizeof init, "%s", g_notes[ni].t);
	if (osk_input(title, init, out, sizeof out)) { note_set(b, c, v, out); toast(out[0] ? "Note saved" : "Note removed"); }
}
static void note_verse(int v)
{
	if (note_find(g_book, g_chap, v) >= 0) g_noteShow = v;
	else note_edit_at(g_book, g_chap, v);
}
static void sel_note(void)
{
	int v = sel_verse();
	g_selActive = 0;
	note_verse(v);
}
static void sel_highlight(void)
{
	int v1, v2;
	sel_verse_range(&v1, &v2);
	if (v1 == v2) {
		toggle_mark('H', g_book, g_chap, v1);
		g_selActive = 0;
		toast(hl_col(g_book, g_chap, v1) ? "Verse highlighted (press again to change colour)" : "Highlight removed");
		return;
	}
	int m = is_mark_range('H', g_book, g_chap, v1, v2);
	if (m) {
		if (++g_marks[m - 1].col <= 4) {
			g_selActive = 0;
			save_all();
			toast("Verses highlighted (press again to change colour)");
			return;
		}
		g_marks[m - 1] = g_marks[--g_nmarks];
		g_selActive = 0;
		save_all();
		toast("Highlight removed");
		return;
	}
	for (int i = g_nmarks - 1; i >= 0; i--) {
		int mv2 = g_marks[i].v2 >= g_marks[i].v ? g_marks[i].v2 : g_marks[i].v;
		if (g_marks[i].kind == 'H' && g_marks[i].b == g_book && g_marks[i].c == g_chap && g_marks[i].v >= v1 && mv2 <= v2) {
			g_marks[i] = g_marks[--g_nmarks];
		}
	}
	if (g_nmarks < (int)(sizeof g_marks / sizeof g_marks[0])) {
		g_marks[g_nmarks++] = (Mark){'H', (short)g_book, (short)g_chap, (short)v1, (short)v2, 1, now_local()};
	}
	g_selActive = 0;
	save_all();
	toast("Verses highlighted (press again to change colour)");
}

static int verse_screen_bounds(int v, int *vx0, int *vy0, int *vx1, int *vy1)
{
	int lh = line_h(), pad = (int)(lh * 0.22f);
	if (pad < 6) pad = 6;
	int found = 0, x0 = SCR_W, y0 = SCR_H, x1 = 0, y1 = 0;
	if (g_layout == 0) {
		for (int li = 0; li < g_nlines; li++) {
			int tx, ytop;
			if (!line_pos(li, &tx, &ytop)) continue;
			if (ytop < HEADER_H + 4 || ytop + lh > SCR_H - FOOTER_H - 4) continue;
			int hy, hh, base = ytop + lh - pad;
			hl_y_band(base, lh, SIZES[g_sizeIdx], &hy, &hh);
			for (int k = 0; k < g_lineWn[li]; k++) {
				const Word *w = &g_words[g_lineWs[li] + k];
				if (w->verse != v) continue;
				int sx0 = tx + w->x - 4, sx1 = tx + w->x + w->w + 4;
				if (sx0 < x0) x0 = sx0;
				if (sx1 > x1) x1 = sx1;
				if (hy < y0) y0 = hy;
				if (hy + hh > y1) y1 = hy + hh;
				found = 1;
			}
		}
	} else {
		int N = lpp();
		for (int c = 0; c < ncols(); c++) {
			int pIdx = g_page + c;
			if (pIdx < 0 || pIdx >= npages()) continue;
			int colFound = 0, tx = col_x(c);
			for (int r = 0; r < N; r++) {
				int li = pIdx * N + r;
				if (li >= g_nlines) break;
				int ytop = HEADER_H + 10 + r * lh;
				int hy, hh, base = ytop + lh - pad;
				hl_y_band(base, lh, SIZES[g_sizeIdx], &hy, &hh);
				for (int k = 0; k < g_lineWn[li]; k++) {
					const Word *w = &g_words[g_lineWs[li] + k];
					if (w->verse != v) continue;
					int sx0 = tx + w->x - 4, sx1 = tx + w->x + w->w + 4;
					if (sx0 < x0) x0 = sx0;
					if (sx1 > x1) x1 = sx1;
					if (hy < y0) y0 = hy;
					if (hy + hh > y1) y1 = hy + hh;
					found = 1; colFound = 1;
				}
			}
			if (colFound) break;
		}
	}
	if (found) { *vx0 = x0; *vy0 = y0; *vx1 = x1; *vy1 = y1; }
	return found;
}

// ---- Reader Drawing
static void draw_line_at(int li, int tx, int ytop, int tw)
{
	(void)tw;
	Line *l = &g_lines[li];
	int lh = line_h(), pad = (int)(lh * 0.22f);
	if (pad < 6) pad = 6;
	int base = ytop + lh - pad;
	float scale = SIZES[g_sizeIdx];
	if (l->style == 2) {
		char up[96];
		if (l->tb > 0 && l->tb <= 73) snprintf(up, sizeof up, "%s %d", book_name(l->tb), l->tc);
		else { int n0 = l->len > 95 ? 95 : l->len; memcpy(up, l->s, n0); up[n0] = 0; }
		int n = (int)strlen(up);
		for (int i = 0; i < n; i++) if ((unsigned char)up[i] < 0x80) up[i] = (char)toupper((unsigned char)up[i]);
		text_serif(tx, base, col_fg(), scale * 1.38f, up, 1);
		return;
	}
	if (l->style == 3) return;
	unsigned int fg = col_fg();
	unsigned int alt = col_cmp_alt();
	int hlY, hlH;
	hl_y_band(base, lh, scale, &hlY, &hlH);
	int hlR = hlH / 2;

	int ws = g_lineWs[li], wn = g_lineWn[li];

	unsigned int curCol;
	if (g_inCurlTex) {
		unsigned int sc0 = col_sel(), bg0 = col_card();
		int a0 = g_night ? 128 : 120, ia = 255 - a0;
		int cr = (((sc0 & 0xFF) * a0) + ((bg0 & 0xFF) * ia)) / 255;
		int cg = ((((sc0 >> 8) & 0xFF) * a0) + (((bg0 >> 8) & 0xFF) * ia)) / 255;
		int cb = ((((sc0 >> 16) & 0xFF) * a0) + (((bg0 >> 16) & 0xFF) * ia)) / 255;
		curCol = RGBA8(cr, cg, cb, 255);
	} else {
		curCol = (col_sel() & 0x00FFFFFFu) | (g_night ? 0x80000000u : 0x78000000u);
	}
	int k = 0;
	while (k < wn) {
		int vnum = g_words[ws + k].verse;
		int k1 = k;
		while (k1 + 1 < wn && g_words[ws + k1 + 1].verse == vnum) k1++;
		int sx0 = tx + g_words[ws + k].x, sx1 = sx0 + g_words[ws + k].w;
		for (int m = k + 1; m <= k1; m++) {
			int wx0 = tx + g_words[ws + m].x, wx1 = wx0 + g_words[ws + m].w;
			if (wx0 < sx0) sx0 = wx0;
			if (wx1 > sx1) sx1 = wx1;
		}
		int hc = hl_col(g_book, g_chap, vnum);
		int isCur = (vnum == g_cur && !g_selActive);
		if (hc) {
			rrect(sx0 - g_hlPad, hlY, (sx1 - sx0) + 2 * g_hlPad, hlH, hlR, hl_rgb(hc));
			if (isCur) rrect(sx0 - 2, hlY + hlH - 2, (sx1 - sx0) + 4, 2, 1, col_acc());
		} else if (isCur) {
			rrect(sx0 - g_hlPad, hlY, (sx1 - sx0) + 2 * g_hlPad, hlH, hlR, curCol);
		}
		k = k1 + 1;
	}

	if (g_selActive && g_selA < g_nwords && g_selB < g_nwords) {
		int lo, hi;
		sel_norm(&lo, &hi);
		unsigned int sc = g_night ? RGBA8(80, 124, 180, 190) : RGBA8(120, 164, 220, 170);
		int j = 0;
		while (j < wn) {
			int w = ws + j;
			if (w < lo || w > hi) { j++; continue; }
			int j1 = j;
			while (j1 + 1 < wn && (ws + j1 + 1) <= hi) j1++;
			int ux0 = tx + g_words[ws + j].x, ux1 = ux0 + g_words[ws + j].w;
			for (int m = j + 1; m <= j1; m++) {
				int wx0 = tx + g_words[ws + m].x, wx1 = wx0 + g_words[ws + m].w;
				if (wx0 < ux0) ux0 = wx0;
				if (wx1 > ux1) ux1 = wx1;
			}
			rrect(ux0 - g_hlPad, hlY, (ux1 - ux0) + 2 * g_hlPad, hlH, hlR, sc);
			j = j1 + 1;
		}
	}

	float scale2 = cmp_scale(scale);
	float supScale = scale * 0.62f;
	if (supScale < 0.58f) supScale = 0.58f;
	int px = scale_to_px(scale);
	int px2 = scale_to_px(scale2);
	int supBase = base - (int)(px * 0.30f + 0.5f);
	for (int i = 0; i < wn; i++) {
		const Word *w = &g_words[ws + i];
		if (w->sup == 2 || w->sup == 3) {
			int bx = tx + w->x;
			int bw = w->w;
			int arm = (int)(px2 * 0.44f + 0.5f);
			if (arm < 5) arm = 5;
			if (arm > bw) arm = bw;
			int th = px2 >= 24 ? 2 : 1;
			int topY = base - (int)(px2 * 0.78f + 0.5f);
			int botY = base + (int)(px2 * 0.14f + 0.5f);
			if (w->sup == 2) {

				vita2d_draw_rectangle(bx, topY, arm, th, alt);
				vita2d_draw_rectangle(bx, topY, th, arm + 2, alt);
			} else {

				vita2d_draw_rectangle(bx + bw - arm, botY - th, arm, th, alt);
				vita2d_draw_rectangle(bx + bw - th, botY - arm - 2, th, arm + 2, alt);
			}
			continue;
		}
		char buf[512];
		int len = w->len > 511 ? 511 : w->len;
		memcpy(buf, w->s, len); buf[len] = 0;
		if (w->sup == 1) {
			int bkm = is_mark('B', g_book, g_chap, w->verse);
			int ntd = note_find(g_book, g_chap, w->verse) >= 0;
			unsigned int sc = (bkm || ntd || w->verse == g_cur) ? col_acc() : col_dim();
			text(tx + w->x, supBase, sc, supScale, buf);
			if (bkm || ntd) {
				int dotY = supBase - (int)(scale_to_px(supScale) * 0.85f) - 2;
				int dotX = tx + w->x + w->w / 2;
				if (bkm && ntd) {
					vita2d_draw_fill_circle(dotX - 3, dotY, 2, col_acc());
					vita2d_draw_fill_circle(dotX + 3, dotY, 2, g_night ? RGBA8(0xF5, 0xB8, 0x64, 255) : RGBA8(0xD4, 0x7E, 0x1A, 255));
				} else {
					vita2d_draw_fill_circle(dotX, dotY, 2, bkm ? col_acc() : (g_night ? RGBA8(0xF5, 0xB8, 0x64, 255) : RGBA8(0xD4, 0x7E, 0x1A, 255)));
				}
			}
		} else {
			text_serif(tx + w->x, base, w->style ? alt : fg, w->style ? scale2 : scale, buf, g_bold);
		}
	}
}

static void adjacent_chapter_label(int dir, char *out, int sz)
{
	if (dir > 0) {
		if (g_chap < g_bib[0].nCh[g_book]) snprintf(out, sz, "%s %d", book_name(g_book), g_chap + 1);
		else if (g_book < 73 && g_bib[0].nCh[g_book + 1]) snprintf(out, sz, "%s 1", book_name(g_book + 1));
		else snprintf(out, sz, "End of Bible");
	} else {
		if (g_chap > 1) snprintf(out, sz, "%s %d", book_name(g_book), g_chap - 1);
		else if (g_book > 1 && g_bib[0].nCh[g_book - 1]) snprintf(out, sz, "%s %d", book_name(g_book - 1), g_bib[0].nCh[g_book - 1]);
		else snprintf(out, sz, "Beginning");
	}
}

static void draw_foreign_page(ChapCache *cc, int ab, int ac, int dir, int pageIdx, int colSlot)
{
	int N = lpp(), lh = line_h();
	int curNp = npages(), sb = g_book, sc = g_chap, scur = g_cur, ssel = g_selActive;
	swap_cache(cc);
	g_book = ab; g_chap = ac; g_cur = -1; g_selActive = 0;
	int np = npages();
	int tIdx = dir > 0 ? pageIdx - curNp : pageIdx + np;
	if (tIdx >= 0 && tIdx < np)
		for (int r = 0; r < N; r++) {
			int li = tIdx * N + r;
			if (li >= g_nlines) break;
			draw_line_at(li, col_x(colSlot), HEADER_H + 10 + r * lh, text_w());
		}
	swap_cache(cc);
	g_book = sb; g_chap = sc; g_cur = scur; g_selActive = ssel;
}

static void draw_page_slot(int pageIdx, int colSlot)
{
	int N = lpp(), lh = line_h();
	if (pageIdx < 0 || pageIdx >= npages()) {
		int dir = pageIdx < 0 ? -1 : 1;
		if (g_layout == 2) {
			int ab, ac;
			if (adj_chap(dir, &ab, &ac)) {
				ChapCache *cc = &g_pre[dir > 0 ? 1 : 0];
				if (cache_ok(cc, ab, ac)) draw_foreign_page(cc, ab, ac, dir, pageIdx, colSlot);
				return;
			}
			if (pageIdx != npages()) return;
		}
		int cx = g_layout == 2 ? (colSlot == 0 ? 42 : SCR_W / 2 + 26) : 64;
		int cw = g_layout == 2 ? SCR_W / 2 - 68 : SCR_W - 128;
		rrect_outline(cx, HEADER_H + 44, cw, 240, 20, col_border(), col_bg());
		const char *sub = dir > 0 ? "NEXT CHAPTER" : "PREVIOUS CHAPTER";
		char msg[64];
		adjacent_chapter_label(dir, msg, sizeof msg);
		text(cx + (cw - twidth(0.8f, sub)) / 2, HEADER_H + 116, col_acc(), 0.8f, sub);
		text_serif(cx + (cw - twidth_serif(1.35f, msg, 1)) / 2, HEADER_H + 166, col_fg(), 1.35f, msg, 1);
		return;
	}
	for (int r = 0; r < N; r++) {
		int li = pageIdx * N + r;
		if (li >= g_nlines) break;
		draw_line_at(li, col_x(colSlot), HEADER_H + 10 + r * lh, text_w());
	}
}

static void draw_spread(int page, int xoff)
{
	for (int c = 0; c < ncols(); c++) draw_page_slot(page + c, c);
	if (g_layout == 2) vita2d_draw_rectangle(SCR_W / 2 - 1 + xoff, HEADER_H + 10, 2, (int)view_h() - 50, col_crease());
}

static vita2d_texture *g_curlTex[2], *g_curlBgTex, *g_blankTex;
static int g_blankNight = -1, g_blankTheme = -1;
static int g_curlCachedPage = -999, g_curlCachedDir = 0, g_curlCachedNight = -1, g_curlCachedTheme = -1, g_curlCachedLayout = -1;
static int g_curlCachedBook = -1, g_curlCachedChap = -1, g_curlCachedSize = -1, g_curlCachedBold = -1, g_curlCachedCur = -1, g_curlCachedPrim = -1, g_curlCachedCmp = -1, g_curlCachedJump = -1;

static void ensure_blank_tex(unsigned int bg)
{
	if (!g_blankTex) {
		g_blankTex = vita2d_create_empty_texture_rendertarget(SCR_W, SCR_H, SCE_GXM_TEXTURE_FORMAT_A8B8G8R8);
		if (g_blankTex) vita2d_texture_set_filters(g_blankTex, SCE_GXM_TEXTURE_FILTER_LINEAR, SCE_GXM_TEXTURE_FILTER_LINEAR);
	}
	if (!g_blankTex || (g_blankNight == g_night && g_blankTheme == g_theme)) return;
	int rx = 8, ry = HEADER_H + 2, rw = SCR_W - 16, rh = SCR_H - HEADER_H - FOOTER_H - 32;
	vita2d_set_clear_color(0x00000000);
	vita2d_start_drawing_advanced(g_blankTex, 0);
	vita2d_disable_clipping();
	vita2d_clear_screen();
	rrect(rx, ry, rw, rh, 18, bg);
	vita2d_end_drawing();
	vita2d_wait_rendering_done();
	vita2d_set_clear_color(0xFF000000);
	g_blankNight = g_night; g_blankTheme = g_theme;
}

static void draw_jump_dest_page(int dir, int ab, int ac, int destPageIdx, int colSlot)
{
	if (destPageIdx < 0) {
		if (dir > 0) {
			int p = npages() + destPageIdx;
			if (p >= 0 && p < npages()) draw_page_slot(p, colSlot);
		}
		return;
	}
	int slot = dir > 0 ? 1 : 0;
	int sb = g_book, sc = g_chap, scur = g_cur;
	swap_cache(&g_pre[slot]);
	g_book = ab; g_chap = ac; g_cur = -1;
	if (destPageIdx >= 0 && destPageIdx < npages()) draw_page_slot(destPageIdx, colSlot);
	swap_cache(&g_pre[slot]);
	g_book = sb; g_chap = sc; g_cur = scur;
}

static void render_page_to_tex(vita2d_texture *tex, int pageIdx, int colSlot, unsigned int bg)
{
	if (!tex) return;
	int rx = 8, ry = HEADER_H + 2, rw = SCR_W - 16, rh = SCR_H - HEADER_H - FOOTER_H - 32, mid = SCR_W / 2;
	vita2d_set_clear_color(0x00000000);
	vita2d_start_drawing_advanced(tex, 0);
	vita2d_disable_clipping();
	vita2d_clear_screen();
	int cx0 = (g_layout == 2 && colSlot == 1) ? mid : rx;
	int cx1 = (g_layout == 2 && colSlot == 0) ? mid : rx + rw;
	vita2d_enable_clipping();
	vita2d_set_clip_rectangle(cx0, ry, cx1, ry + rh);
	rrect(rx, ry, rw, rh, 18, bg);
	g_inCurlTex = 1;
	draw_page_slot(pageIdx, colSlot);
	g_inCurlTex = 0;
	vita2d_disable_clipping();
	vita2d_end_drawing();
	vita2d_set_clear_color(0xFF000000);
}

static void render_jump_dest_to_tex(vita2d_texture *tex, int dir, int ab, int ac, int destPageIdx, int colSlot, unsigned int bg)
{
	if (!tex) return;
	int rx = 8, ry = HEADER_H + 2, rw = SCR_W - 16, rh = SCR_H - HEADER_H - FOOTER_H - 32, mid = SCR_W / 2;
	vita2d_set_clear_color(0x00000000);
	vita2d_start_drawing_advanced(tex, 0);
	vita2d_disable_clipping();
	vita2d_clear_screen();
	int cx0 = (g_layout == 2 && colSlot == 1) ? mid : rx;
	int cx1 = (g_layout == 2 && colSlot == 0) ? mid : rx + rw;
	vita2d_enable_clipping();
	vita2d_set_clip_rectangle(cx0, ry, cx1, ry + rh);
	rrect(rx, ry, rw, rh, 18, bg);
	g_inCurlTex = 1;
	draw_jump_dest_page(dir, ab, ac, destPageIdx, colSlot);
	g_inCurlTex = 0;
	vita2d_disable_clipping();
	vita2d_end_drawing();
	vita2d_set_clear_color(0xFF000000);
}

static int jump_dest_base(int dir)
{
	if (g_layout != 2) return 0;
	int np = npages();
	int destOff;
	if (dir > 0) {
		destOff = (g_off + np) & 1;
	} else {
		int N = lpp();
		int npPrev = (g_pre[0].nlines + N - 1) / N;
		if (npPrev < 1) npPrev = 1;
		destOff = (g_off + npPrev) & 1;
	}
	return -destOff;
}

static void render_curl_bg_to_tex(vita2d_texture *tex, int dir, int haveAdj, int ab, int ac, unsigned int bg)
{
	if (!tex) return;
	int rx = 8, ry = HEADER_H + 2, rw = SCR_W - 16, rh = SCR_H - HEADER_H - FOOTER_H - 32, mid = SCR_W / 2;
	vita2d_set_clear_color(0x00000000);
	vita2d_start_drawing_advanced(tex, 0);
	vita2d_disable_clipping();
	vita2d_clear_screen();
	rrect(rx, ry, rw, rh, 18, bg);
	g_inCurlTex = 1;
	vita2d_enable_clipping();
	if (g_layout == 2) {
		int nextBase = g_page + dir * 2;
		int dBase = (g_animChapJump && haveAdj) ? jump_dest_base(dir) : 0;
		vita2d_set_clip_rectangle(rx, ry, mid, ry + rh);
		if (g_animChapJump && dir < 0 && haveAdj) draw_jump_dest_page(dir, ab, ac, dBase, 0);
		else draw_page_slot(dir > 0 ? g_page : nextBase, 0);
		vita2d_set_clip_rectangle(mid, ry, rx + rw, ry + rh);
		if (g_animChapJump && dir > 0 && haveAdj) draw_jump_dest_page(dir, ab, ac, dBase + 1, 1);
		else draw_page_slot(dir > 0 ? nextBase + 1 : g_page + 1, 1);
		vita2d_set_clip_rectangle(rx, ry, rx + rw, ry + rh);
		vita2d_draw_rectangle(mid - 1, HEADER_H + 10, 2, rh - 18, col_crease());
	} else {
		vita2d_set_clip_rectangle(rx, ry, rx + rw, ry + rh);
		if (dir > 0 && haveAdj) {
			int sb = g_book, sc = g_chap, scur = g_cur;
			swap_cache(&g_pre[1]); g_book = ab; g_chap = ac; g_cur = -1;
			draw_page_slot(0, 0);
			swap_cache(&g_pre[1]); g_book = sb; g_chap = sc; g_cur = scur;
		} else {
			draw_page_slot(dir > 0 ? g_page + 1 : g_page, 0);
		}
	}
	g_inCurlTex = 0;
	vita2d_disable_clipping();
	vita2d_end_drawing();
	vita2d_set_clear_color(0xFF000000);
}

static void prepare_curl_textures(void)
{
	int dir = g_dragX < 0 ? 1 : -1;
	unsigned int paper = col_card();
	ensure_blank_tex(paper);
	for (int i = 0; i < 2; i++) {
		if (!g_curlTex[i]) {
			g_curlTex[i] = vita2d_create_empty_texture_rendertarget(SCR_W, SCR_H, SCE_GXM_TEXTURE_FORMAT_A8B8G8R8);
			if (g_curlTex[i]) vita2d_texture_set_filters(g_curlTex[i], SCE_GXM_TEXTURE_FILTER_LINEAR, SCE_GXM_TEXTURE_FILTER_LINEAR);
		}
	}
	if (!g_curlBgTex) {
		g_curlBgTex = vita2d_create_empty_texture_rendertarget(SCR_W, SCR_H, SCE_GXM_TEXTURE_FORMAT_A8B8G8R8);
		if (g_curlBgTex) vita2d_texture_set_filters(g_curlBgTex, SCE_GXM_TEXTURE_FILTER_LINEAR, SCE_GXM_TEXTURE_FILTER_LINEAR);
	}
	if (!g_curlTex[0] || !g_curlTex[1]) return;
	if (g_curlCachedPage == g_page && g_curlCachedDir == dir && g_curlCachedNight == g_night && g_curlCachedTheme == g_theme &&
		g_curlCachedLayout == g_layout && g_curlCachedBook == g_book && g_curlCachedChap == g_chap &&
		g_curlCachedSize == g_sizeIdx && g_curlCachedBold == g_bold && g_curlCachedCur == g_cur &&
		g_curlCachedPrim == g_prim && g_curlCachedCmp == g_cmp && g_curlCachedJump == g_animChapJump) return;
	int leavingSep = g_animChapJump || (dir > 0 && g_page >= sep_page()) || (dir < 0 && g_page - page_step() < 0);
	int ab = 0, ac = 0, slot = dir > 0 ? 1 : 0;
	int haveAdj = leavingSep && adj_chap(dir, &ab, &ac) && cache_ok(&g_pre[slot], ab, ac);
	render_curl_bg_to_tex(g_curlBgTex, dir, haveAdj, ab, ac, paper);
	if (g_layout == 2) {
		render_page_to_tex(g_curlTex[0], dir > 0 ? g_page + 1 : g_page, dir > 0 ? 1 : 0, paper);
		if (g_animChapJump && haveAdj) {
			int dBase = jump_dest_base(dir);
			render_jump_dest_to_tex(g_curlTex[1], dir, ab, ac, dir > 0 ? dBase : dBase + 1, dir > 0 ? 0 : 1, paper);
		} else {
			int nextBase = g_page + dir * 2;
			render_page_to_tex(g_curlTex[1], dir > 0 ? nextBase : nextBase + 1, dir > 0 ? 0 : 1, paper);
		}
	} else {

		if (dir > 0) {
			render_page_to_tex(g_curlTex[0], g_page, 0, paper);
		} else {
			if (haveAdj) {
				int sb = g_book, sc = g_chap, scur = g_cur;
				swap_cache(&g_pre[0]);
				g_book = ab; g_chap = ac; g_cur = -1;
				int tgtPg = g_animChapJump ? 0 : (npages() > 0 ? npages() - 1 : 0);
				render_page_to_tex(g_curlTex[0], tgtPg, 0, paper);
				swap_cache(&g_pre[0]);
				g_book = sb; g_chap = sc; g_cur = scur;
			} else {
				render_page_to_tex(g_curlTex[0], g_page - 1, 0, paper);
			}
		}
	}
	vita2d_wait_rendering_done();
	g_curlCachedPage = g_page; g_curlCachedDir = dir; g_curlCachedNight = g_night; g_curlCachedTheme = g_theme;
	g_curlCachedLayout = g_layout; g_curlCachedBook = g_book; g_curlCachedChap = g_chap;
	g_curlCachedSize = g_sizeIdx; g_curlCachedBold = g_bold; g_curlCachedCur = g_cur;
	g_curlCachedPrim = g_prim; g_curlCachedCmp = g_cmp; g_curlCachedJump = g_animChapJump;
}

typedef struct { float x, y; } cpt;
typedef struct { float nx, ny, travel, radius, w, h; } curl_fold;
typedef struct { cpt src[10], dst[10]; int n, back; float normal; } curl_poly;
#define CURL_MAXPOLY 40
#define CURL_BANDS 16
#define CURL_PI 3.14159265358979f

static float curl_dist(const curl_fold *f, float px, float py)
{
	return f->nx * (px - f->w) + f->ny * (py - f->h) + f->travel * 0.5f;
}

static int curl_clip(const cpt *in, int nin, const curl_fold *f, float boundary, int above, cpt *out)
{
	int nout = 0;
	if (nin == 0) return 0;
	cpt prev = in[nin - 1];
	float prevD = curl_dist(f, prev.x, prev.y) - boundary;
	int prevIn = above ? (prevD >= 0.0f) : (prevD <= 0.0f);
	for (int i = 0; i < nin; i++) {
		cpt cur = in[i];
		float curD = curl_dist(f, cur.x, cur.y) - boundary;
		int curIn = above ? (curD >= 0.0f) : (curD <= 0.0f);
		if (curIn != prevIn && nout < 10) {
			float t = prevD / (prevD - curD);
			out[nout].x = prev.x + (cur.x - prev.x) * t;
			out[nout].y = prev.y + (cur.y - prev.y) * t;
			nout++;
		}
		if (curIn && nout < 10) out[nout++] = cur;
		prev = cur; prevD = curD; prevIn = curIn;
	}
	return nout;
}

static void curl_emit(curl_poly *list, int *count, const cpt *poly, int n, const curl_fold *f, int forward, int back,
	float low, float high, float sinL, float sinH, float cosL, float cosH, int region, float xOff, float yOff)
{
	if (n < 3 || *count >= CURL_MAXPOLY) return;
	curl_poly *cp = &list[(*count)++];
	float nSum = 0.0f;
	for (int i = 0; i < n; i++) {
		float px = poly[i].x, py = poly[i].y;
		float d = curl_dist(f, px, py);
		float q = d, z = 0.0f, normal = 1.0f;
		if (region == 1) {
			float t = (d - low) / (high - low);
			if (t < 0.0f) t = 0.0f;
			if (t > 1.0f) t = 1.0f;
			q = f->radius * (sinL + (sinH - sinL) * t);
			normal = cosL + (cosH - cosL) * t;
			z = f->radius * (1.0f - normal);
		} else if (region == 2) {
			q = CURL_PI * f->radius - d;
			z = 2.0f * f->radius;
			normal = -1.0f;
		}
		float x = px + f->nx * (q - d), y = py + f->ny * (q - d);
		x += (x - f->w * 0.5f) * (z / 1800.0f);
		y += (y - f->h * 0.5f) * (z / 1800.0f);
		float fx = forward ? x : f->w - x;
		float sx = (forward == back) ? (f->w - px) : px;
		cp->dst[i].x = xOff + fx; cp->dst[i].y = yOff + y;
		cp->src[i].x = sx;        cp->src[i].y = py;
		nSum += normal;
	}
	cp->n = n; cp->back = back; cp->normal = nSum / (float)n;
}

static float curl_sinf(float x)
{
	float s = 1.0f;
	if (x < 0.0f) { s = -1.0f; x = -x; }
	if (x > CURL_PI * 0.5f) x = CURL_PI - x;
	if (x < 0.0f) x = 0.0f;
	float x2 = x * x;
	return s * x * (1.0f - x2 * (1.0f / 6.0f - x2 * (1.0f / 120.0f - x2 * (1.0f / 5040.0f))));
}
static float curl_cosf(float x) { return curl_sinf(CURL_PI * 0.5f - x); }
static float curl_sqrtf(float x)
{
	if (x <= 0.0f) return 0.0f;
	float g = x > 100.0f ? (x * 0.03125f) : (x * 0.5f + 0.5f);
	for (int i = 0; i < 12; i++) g = 0.5f * (g + x / g);
	return g;
}

static int curl_build(curl_poly *list, float w, float h, float progress, int forward, float xOff, float yOff)
{
	int count = 0;
	cpt page[4] = {{0, 0}, {w, 0}, {w, h}, {0, h}};
	cpt a[10], b[10];
	if (progress < 0.0f) progress = 0.0f;
	if (progress > 0.999f) progress = 0.999f;
	float bend = curl_sinf(CURL_PI * progress);
	float dx = 2.0f * w * progress, dy = h * 0.14f * bend;
	float travel = curl_sqrtf(dx * dx + dy * dy);
	curl_fold f;
	f.nx = travel > 0.0f ? dx / travel : 1.0f;
	f.ny = travel > 0.0f ? dy / travel : 0.0f;
	f.travel = travel;
	f.radius = 40.0f * bend; if (f.radius < 0.001f) f.radius = 0.001f;
	f.w = w; f.h = h;
	int n = curl_clip(page, 4, &f, 0.0f, 0, a);
	curl_emit(list, &count, a, n, &f, forward, 0, 0, 0, 0, 0, 1, 1, 0, xOff, yOff);
	if (progress <= 0.0f) return count;
	for (int k = 0; k < CURL_BANDS; k++) {
		float ang0 = CURL_PI * k / CURL_BANDS, ang1 = CURL_PI * (k + 1) / CURL_BANDS;
		float low = f.radius * ang0, high = f.radius * ang1;
		n = curl_clip(page, 4, &f, low, 1, a);
		n = curl_clip(a, n, &f, high, 0, b);
		if (n < 3) continue;
		curl_emit(list, &count, b, n, &f, forward, k >= CURL_BANDS / 2, low, high, curl_sinf(ang0), curl_sinf(ang1), curl_cosf(ang0), curl_cosf(ang1), 1, xOff, yOff);
	}
	n = curl_clip(page, 4, &f, CURL_PI * f.radius, 1, a);
	curl_emit(list, &count, a, n, &f, forward, 1, 0, 0, 0, 0, -1, -1, 2, xOff, yOff);
	return count;
}

static void curl_draw(const curl_poly *list, int count, vita2d_texture *frontTex, float frontX,
	vita2d_texture *backTex, float backX, float texY)
{
	for (int pass = 0; pass < 2; pass++) {
		vita2d_texture *tex = pass ? backTex : frontTex;
		float xBase = pass ? backX : frontX;
		if (!tex) continue;
		float tw = (float)vita2d_texture_get_width(tex), th = (float)vita2d_texture_get_height(tex);
		for (int i = 0; i < count; i++) {
			const curl_poly *p = &list[i];
			if (p->back != pass || p->n < 3) continue;
			vita2d_texture_vertex *v = (vita2d_texture_vertex *)vita2d_pool_memalign(
				p->n * sizeof(vita2d_texture_vertex), 16);
			if (!v) return;
			for (int k = 0; k < p->n; k++) {
				v[k].x = p->dst[k].x; v[k].y = p->dst[k].y; v[k].z = 0.5f;
				v[k].u = (xBase + p->src[k].x) / tw;
				v[k].v = (texY + p->src[k].y) / th;
			}
			float shade = 1.0f - fabsf(p->normal);
			if (shade < 0.0f) shade = 0.0f;
			int lum = (shade > 0.04f) ? 255 - (int)(90.0f * shade) : 255;
			vita2d_draw_array_textured(tex, SCE_GXM_PRIMITIVE_TRIANGLE_FAN, v, p->n, RGBA8(lum, lum, lum, 255));
		}
	}
}

static void draw_flip(void)
{
	int rx = 8, ry = HEADER_H + 2, rw = SCR_W - 16, rh = SCR_H - HEADER_H - FOOTER_H - 32;
	int dir = g_dragX < 0 ? 1 : -1;
	float p = fabsf(g_dragX) / flip_span();
	if (p > 1.0f) p = 1.0f;
	vita2d_set_clip_rectangle(rx, ry, rx + rw, ry + rh);
	if (g_curlBgTex) vita2d_draw_texture(g_curlBgTex, 0, 0);
	if (g_layout == 2) {
		int mid = SCR_W / 2, halfW = rw / 2;
		curl_poly polys[CURL_MAXPOLY];
		int npoly = curl_build(polys, (float)halfW, (float)rh, p, dir > 0, dir > 0 ? (float)mid : (float)rx, (float)ry);
		vita2d_set_clip_rectangle(0, HEADER_H - 10, SCR_W, SCR_H - FOOTER_H);
		curl_draw(polys, npoly, g_curlTex[0], dir > 0 ? (float)mid : (float)rx,
			g_curlTex[1], dir > 0 ? (float)rx : (float)mid, (float)ry);
	} else {
		curl_poly polys[CURL_MAXPOLY];
		float cp = (dir > 0) ? p : (1.0f - p);
		int npoly = curl_build(polys, (float)rw, (float)rh, cp, 1, (float)rx, (float)ry);
		vita2d_set_clip_rectangle(0, HEADER_H - 10, SCR_W, SCR_H - FOOTER_H);
		curl_draw(polys, npoly, g_curlTex[0], (float)rx, g_blankTex, (float)rx, (float)ry);
	}
}

static int nav_y(void) { return 504; }
static const char *LAYOUT_NAMES[3] = {"Scroll", "One page", "Book (2 pages)"};

typedef struct {
	int bx, bw, vx, vw, aax, aaw, bkx, bkw, hmx, hmw, y, h;
} ReaderHdr;

static void get_reader_hdr(ReaderHdr *h, char *bp, int bsz, char *vp, int vsz)
{
	char rbuf[64], vbuf[96];
	snprintf(rbuf, sizeof rbuf, "%s %d", book_name(g_book), g_chap);
	trunc_fit(rbuf, 0.82f, 200);
	snprintf(bp, bsz, "{O} %s", rbuf);

	snprintf(vbuf, sizeof vbuf, "%s %s", g_bib[0].lang, g_bib[0].ver);
	trunc_fit(vbuf, 0.8f, 180);
	snprintf(vp, vsz, "{S} %s", vbuf);

	h->y = 7; h->h = 26;
	h->bx = 14;
	h->bw = hint_width(0.82f, bp) + 38;
	h->hmw = 36;
	h->hmx = SCR_W - 14 - h->hmw;
	h->bkw = 48;
	h->bkx = h->hmx - 8 - h->bkw;
	h->aaw = hint_width(0.82f, "{M} Aa") + 22;
	h->aax = h->bkx - 8 - h->aaw;
	h->vw = hint_width(0.8f, vp) + 38;
	h->vx = h->aax - 8 - h->vw;
}

static const char *vb_lbl(int i)
{
	static const char *l[3] = {"{T} Highlight", "{S} Note", "{X} Bookmark"};
	if (i == 1 && note_find(g_book, g_chap, g_cur) >= 0) return "{S} Show Note";
	return l[i];
}
static int reader_ew(void) { char el[32]; snprintf(el, sizeof el, "{E} %s", g_night ? tr(T_LIGHT_MODE) : tr(T_DARK_MODE)); return hint_width(0.82f, el) + 24; }

static int verse_bar_layout(int *fx, int *fy, int *fw, int *fh, int bx[3], int bw[3])
{
	int vx0, vy0, vx1, vy1;
	if (!verse_screen_bounds(g_cur, &vx0, &vy0, &vx1, &vy1)) return 0;
	int gap = 5, pad = 5, sum = 0;
	for (int i = 0; i < 3; i++) {
		bw[i] = hint_width(0.76f, vb_lbl(i)) + 18;
		sum += bw[i];
	}
	*fw = pad * 2 + sum + gap * 2;
	*fh = 34;
	int cx = (vx0 + vx1) / 2;
	*fx = cx - *fw / 2;
	if (*fx < 16) *fx = 16;
	if (*fx + *fw > SCR_W - 16) *fx = SCR_W - 16 - *fw;
	*fy = vy0 - *fh - 8;
	if (*fy < HEADER_H + 6) *fy = vy1 + 8;
	if (*fy + *fh > SCR_H - FOOTER_H - 36) *fy = vy0 > HEADER_H + *fh + 10 ? vy0 - *fh - 6 : HEADER_H + 6;
	int cur = *fx + pad;
	for (int i = 0; i < 3; i++) {
		bx[i] = cur;
		cur += bw[i] + gap;
	}
	return 1;
}

static void draw_overlay(void)
{
	if (!g_ui) return;
	vita2d_draw_rectangle(0, 0, SCR_W, SCR_H, RGBA8(0, 0, 0, 115));
	if (g_ui == 1) {
		rrect_outline(230, 99, 500, 400, 22, col_border(), col_card());
		const char *ht = tr(T_READER_SETTINGS);
		text_b(480 - twidth_b(1.3f, ht) / 2, text_y_center(105, 42, 1.3f), col_fg(), 1.3f, ht);
		vita2d_draw_rectangle(250, 153, 460, 1, col_border());
		char v[100];
		const char *lab[5] = {tr(T_LAYOUT), tr(T_TEXT_SIZE), tr(T_BOLD_TEXT), tr(T_DARK_MODE), "Save Reading Session"};
		if (g_setSel > 4) g_setSel = 4;
		for (int i = 0; i < 5; i++) {
			int y = 163 + i * 54, by = text_y_center(y, 44, 1.0f);
			int act = (i == g_setSel);
			if (act) rrect(248, y, 464, 44, 22, col_sel());
			text_b(270, by, col_fg(), 1.0f, lab[i]);
			if (i == 2) {
				draw_toggle(642, y + 9, g_bold);
			} else if (i == 3) {
				draw_toggle(642, y + 9, g_night);
			} else if (i == 4) {

			} else {
				if (i == 0) snprintf(v, sizeof v, "%s", LAYOUT_NAMES[g_layout]);
				else snprintf(v, sizeof v, "%d", g_sizeIdx + 1);
				draw_choice_pill(492, y + 5, 206, 34, v, 0.94f, col_fg(), act);
			}
		}
		vita2d_draw_rectangle(250, 439, 460, 1, col_border());
		char fht[120];
		snprintf(fht, sizeof fht, "{O} %s    {D} Navigate    {X} Change", tr(T_CLOSE));
		draw_hint(480 - hint_width(0.84f, fht) / 2, text_y_center(443, 52, 0.84f), col_dim(), 0.84f, fht);
	} else if (g_ui == 2) {
		int rows = (g_cmp >= 0) ? 3 : 2;
		if (g_popSel >= rows) g_popSel = rows - 1;
		int bh = 128 + rows * 56, by = (SCR_H - bh) / 2;
		rrect_outline(210, by, 540, bh, 22, col_border(), col_card());
		const char *ht = tr(T_SWITCH_VER);
		text_b(480 - twidth_b(1.3f, ht) / 2, text_y_center(by + 8, 42, 1.3f), col_fg(), 1.3f, ht);
		vita2d_draw_rectangle(230, by + 56, 500, 1, col_border());
		const char *lab[3] = {tr(T_COMPARE_MODE), tr(T_VER1), tr(T_VER2)};
		for (int i = 0; i < rows; i++) {
			int y = by + 68 + i * 56, ty = text_y_center(y, 46, 1.0f);
			int act = (i == g_popSel);
			if (act) rrect(228, y, 504, 46, 23, col_sel());
			char lb[80]; snprintf(lb, sizeof lb, "%s", lab[i]);
			trunc_fit_b(lb, 1.0f, 208);
			text_b(252, ty, col_fg(), 1.0f, lb);
			if (i == 0) {
				draw_toggle(664, y + 9, g_cmp >= 0);
			} else if (i == 1) {
				char v[120];
				snprintf(v, sizeof v, "%s %s", g_bib[0].lang, g_bib[0].ver);
				draw_choice_pill(474, y + 6, 244, 34, v, 0.92f, col_fg(), act);
			} else {
				char v[120];
				snprintf(v, sizeof v, "%s %s", g_bib[1].lang, g_bib[1].ver);
				draw_choice_pill(474, y + 6, 244, 34, v, 0.92f, col_cmp_alt(), act);
			}
		}
		vita2d_draw_rectangle(230, by + bh - 48, 500, 1, col_border());
		char fht[120];
		snprintf(fht, sizeof fht, "{O} %s    {D} Navigate    {X} Change", tr(T_CLOSE));
		draw_hint(480 - hint_width(0.82f, fht) / 2, text_y_center(by + bh - 46, 44, 0.82f), col_dim(), 0.82f, fht);
	}
}

static void draw_reader(void)
{
	Bible *a = &g_bib[0];
	rrect_shadow(8, HEADER_H + 2, SCR_W - 16, SCR_H - HEADER_H - FOOTER_H - 32, 18);
	rrect(8, HEADER_H + 2, SCR_W - 16, SCR_H - HEADER_H - FOOTER_H - 32, 18, col_card());
	if (g_layout == 0) {
		vita2d_enable_clipping();
		vita2d_set_clip_rectangle(12, HEADER_H + 4, SCR_W - 12, SCR_H - FOOTER_H - 32);
		int lh = line_h(), first = (int)(g_scroll / lh);
		if (first < 0) first = 0;
		for (int i = first; i < g_nlines; i++) {
			int ytop = HEADER_H + 10 + i * lh - (int)g_scroll;
			if (ytop > SCR_H - FOOTER_H) break;
			draw_line_at(i, col_x(0), ytop, text_w());
		}
		int curEndY = HEADER_H + 10 + (g_nlines + SCROLL_CHAP_GAP) * lh - (int)g_scroll;
		int nb, nc;
		if (curEndY < SCR_H - FOOTER_H && adj_chap(1, &nb, &nc) && cache_ok(&g_pre[1], nb, nc)) {
			int sb = g_book, sc = g_chap, scur = g_cur, ssel = g_selActive;
			swap_cache(&g_pre[1]);
			g_book = nb; g_chap = nc; g_cur = -1; g_selActive = 0;
			for (int i = 0; i < g_nlines; i++) {
				int ytop = curEndY + i * lh;
				if (ytop > SCR_H - FOOTER_H) break;
				draw_line_at(i, col_x(0), ytop, text_w());
			}
			swap_cache(&g_pre[1]);
			g_book = sb; g_chap = sc; g_cur = scur; g_selActive = ssel;
		}
		vita2d_disable_clipping();
	} else {
		vita2d_enable_clipping();
		vita2d_set_clip_rectangle(0, HEADER_H, SCR_W, SCR_H - FOOTER_H);
		if (fabsf(g_dragX) > 1.0f) draw_flip();
		else draw_spread(g_page, 0);
		vita2d_disable_clipping();
		if (!g_selActive) {
			int ny = nav_y();
			char pl[32], nl[32];
			snprintf(pl, sizeof pl, "{<} %s", tr(T_PREV));
			snprintf(nl, sizeof nl, "%s {>}", tr(T_NEXT));
			char el[32]; snprintf(el, sizeof el, "{E} %s", g_night ? tr(T_LIGHT_MODE) : tr(T_DARK_MODE));
			int ew = reader_ew();
			pill_w(14, ny, ew, 28, el, 0.82f, 0, col_surf(), col_fg());
			pill_w(14 + ew + 8, ny, 102, 28, pl, 0.82f, 0, col_surf(), col_fg());
			pill_w(SCR_W - 116, ny, 102, 28, nl, 0.82f, 0, col_surf(), col_fg());
		}
	}
	if (g_layout == 0 && !g_selActive) {
		const char *sh = "{E} Dark/Light   {M} Settings   {S} Version   {T} Highlight   {L}/{R} Chapter   {O} Books   {X} Actions";
		draw_hint(SCR_W / 2 - hint_width(0.74f, sh) / 2, SCR_H - 9, col_dim(), 0.74f, sh);
	}
	if (g_verseBar && !g_selActive && !g_ui && fabsf(g_dragX) <= 1.0f) {
		int fx, fy, fw, fh, bx[3], bw[3];
		if (verse_bar_layout(&fx, &fy, &fw, &fh, bx, bw)) {
			rrect(fx, fy + 2, fw, fh, 17, RGBA8(24, 18, 12, g_night ? 80 : 28));
			rrect_outline(fx, fy, fw, fh, 17, col_border(), col_card());
			int active[3] = {
				hl_col(g_book, g_chap, g_cur) > 0,
				note_find(g_book, g_chap, g_cur) >= 0,
				is_mark('B', g_book, g_chap, g_cur) > 0
			};
			for (int i = 0; i < 3; i++)
				pill_w(bx[i], fy + 4, bw[i], 26, vb_lbl(i), 0.76f, 0, active[i] ? col_sel() : col_surf(), active[i] ? col_acc() : col_fg());
		}
	}
	if (g_selActive && g_selA < g_nwords && g_selB < g_nwords) {
		for (int h = 0; h < 2; h++) {
			int hx, hy;
			if (handle_pos(h, &hx, &hy)) {
				vita2d_draw_rectangle(hx - 1, hy - 14, 3, 14, col_acc());
				vita2d_draw_fill_circle(hx, hy + 2, 10, col_acc());
				vita2d_draw_fill_circle(hx, hy + 2, 4, col_card());
			}
		}
		static const char *tb[3] = {"{O} Cancel", "{S} Highlight", "{T} Note"};
		int bx = 24;
		for (int i = 0; i < 3; i++) bx += pill_h(bx, SCR_H - FOOTER_H - 30, 26, tb[i], 0.84f, 0, i == 1 ? col_sel() : col_surf(), i == 1 ? col_acc() : col_fg()) + 10;
	}

	char bp[80], vp[120];
	ReaderHdr h;
	get_reader_hdr(&h, bp, sizeof bp, vp, sizeof vp);

	int bAct = 0;
	unsigned int bFg = bAct ? col_on_acc() : col_on_pri();
	rrect_outline(h.bx, h.y, h.bw, h.h, 13, bAct ? 0 : col_border(), bAct ? col_acc() : col_pri());
	draw_hint(h.bx + 12, text_y_center(h.y, h.h, 0.82f), bFg, 0.82f, bp);
	draw_arrow_down(h.bx + h.bw - 15, h.y + h.h / 2, bFg);

	if (g_cmp >= 0) {
		char cm[48]; snprintf(cm, sizeof cm, "(%s / %s)", a->ver, g_bib[1].ver);
		if (h.bx + h.bw + 12 + twidth(0.75f, cm) < h.vx - 8)
			text(h.bx + h.bw + 10, text_y_center(h.y, h.h, 0.75f), col_dim(), 0.75f, cm);
	}

	int vAct = (g_ui == 2);
	rrect_outline(h.vx, h.y, h.vw, h.h, 13, vAct ? 0 : col_border(), vAct ? col_acc() : col_surf());
	draw_hint(h.vx + 12, text_y_center(h.y, h.h, 0.8f), vAct ? col_on_acc() : col_fg(), 0.8f, vp);
	draw_arrow_down(h.vx + h.vw - 15, h.y + h.h / 2, vAct ? col_on_acc() : col_fg());

	pill_w(h.aax, h.y, h.aaw, h.h, "{M} Aa", 0.82f, g_ui == 1 ? 0 : col_border(), g_ui == 1 ? col_acc() : col_surf(), g_ui == 1 ? col_on_acc() : col_fg());

	int bkm = is_mark('B', g_book, g_chap, g_cur);
	unsigned int bkFg = bkm ? col_on_acc() : col_fg();
	rrect_outline(h.bkx, h.y, h.bkw, h.h, 13, bkm ? 0 : col_border(), bkm ? col_acc() : col_surf());
	draw_ps_btn_col(h.bkx + 15, h.y + h.h / 2, 8, 'X', bkFg);
	draw_bookmark_icon(h.bkx + 28, h.y + (h.h - 14) / 2, bkm, bkFg);

	rrect_outline(h.hmx, h.y, h.hmw, h.h, 13, col_border(), col_surf());
	draw_home_icon(h.hmx + h.hmw / 2, h.y + h.h / 2, col_fg(), col_surf());

	if (g_toastT > 0) {
		int w = twidth(0.95f, g_toast) + 36;
		rrect(SCR_W / 2 - w / 2, HEADER_H + 6, w, 34, 17, g_night ? RGBA8(230, 230, 235, 235) : RGBA8(40, 48, 60, 235));
		text(SCR_W / 2 - w / 2 + 18, text_y_center(HEADER_H + 6, 34, 0.95f), g_night ? RGBA8(20, 24, 30, 255) : RGBA8(255, 255, 255, 255), 0.95f, g_toast);
	}
	draw_overlay();
}

// ---- Persistence
static void save_all(void)
{
	if (g_loading) return;
	if (g_screen == S_READ && g_activeSess >= 0) sess_sync_active();
	sceIoMkdir("ux0:data", 0777);
	sceIoMkdir(DATA_DIR, 0777);
	FILE *f = fopen(STATE_FILE, "w");
	if (f) {
		fprintf(f, "%s %d %d %d %d %d %d %s %d %d %d %d %d %d\n", g_prim >= 0 ? g_inst[g_prim].file : "-", g_book, g_chap, g_cur,
			g_night, g_sizeIdx, 0, g_cmp >= 0 ? g_inst[g_cmp].file : "-", g_insecure, g_layout, g_bold, g_theme, g_appLang, 0);
		fclose(f);
	}
	f = fopen(DATA_DIR "/settings.txt", "w");
	if (f) {
		fprintf(f, "%d %d %d %d %d %d %d %d %d\n", g_night, g_sizeIdx, 0, g_insecure, g_layout, g_bold, g_theme, g_appLang, 0);
		fclose(f);
	}
	f = fopen(DATA_DIR "/sessions.txt", "w");
	if (f) {
		fprintf(f, "L %lld\n", g_lastRead);
		for (int i = 0; i < g_nsess; i++) fprintf(f, "%d %d %d %lld %lld\n", g_sess[i].b, g_sess[i].c, g_sess[i].v, g_sess[i].saved, g_sess[i].read);
		fclose(f);
	}
	f = fopen(MARKS_FILE, "w");
	if (f) {
		for (int i = 0; i < g_nmarks; i++) {
			int v2 = g_marks[i].v2 >= g_marks[i].v ? g_marks[i].v2 : g_marks[i].v;
			fprintf(f, "%c %d %d %d %d %lld %d\n", g_marks[i].kind, g_marks[i].b, g_marks[i].c, g_marks[i].v, g_marks[i].col, g_marks[i].ts, v2);
		}
		fclose(f);
	}
	f = fopen(DATA_DIR "/notes.txt", "w");
	if (f) {
		for (int i = 0; i < g_nnotes; i++) fprintf(f, "%d %d %d %s\n", g_notes[i].b, g_notes[i].c, g_notes[i].v, g_notes[i].t);
		fclose(f);
	}
	f = fopen(DATA_DIR "/guide_notes.txt", "w");
	if (f) {
		for (int i = 0; i < GUIDE_COUNT; i++)
			if (g_guideNotes[i][0]) fprintf(f, "%d %s\n", i, g_guideNotes[i]);
		fclose(f);
	}
}

static void load_all(void)
{
	g_loading = 1;
	char pf[100] = "-", cf[100] = "-";
	FILE *f = fopen(MARKS_FILE, "r");
	if (f) {
		char ln[128];
		while (g_nmarks < (int)(sizeof g_marks / sizeof g_marks[0]) && fgets(ln, sizeof ln, f)) {
			char k; int b, c, v, col, v2 = 0; long long ts = 0;
			int got = sscanf(ln, " %c %d %d %d %d %lld %d", &k, &b, &c, &v, &col, &ts, &v2);
			if (got >= 5) {
				if (got < 6) ts = 0;
				if (got < 7 || v2 < v) v2 = v;
				g_marks[g_nmarks++] = (Mark){k, (short)b, (short)c, (short)v, (short)v2, (char)col, ts};
			}
		}
		fclose(f);
	}
	f = fopen(DATA_DIR "/notes.txt", "r");
	if (f) {
		char ln[260];
		while (g_nnotes < (int)(sizeof g_notes / sizeof g_notes[0]) && fgets(ln, sizeof ln, f)) {
			int nb, nc, nv, off = 0;
			if (sscanf(ln, "%d %d %d %n", &nb, &nc, &nv, &off) >= 3 && off > 0) {
				ln[strcspn(ln, "\r\n")] = 0;
				note_set(nb, nc, nv, ln + off);
			}
		}
		fclose(f);
	}
	f = fopen(DATA_DIR "/guide_notes.txt", "r");
	if (f) {
		char ln[300];
		while (fgets(ln, sizeof ln, f)) {
			int gi = -1, off = 0;
			if (sscanf(ln, "%d %n", &gi, &off) >= 1 && off > 0 && gi >= 0 && gi < GUIDE_COUNT) {
				ln[strcspn(ln, "\r\n")] = 0;
				snprintf(g_guideNotes[gi], sizeof g_guideNotes[gi], "%s", ln + off);
			}
		}
		fclose(f);
	}
	f = fopen(SOURCE_FILE, "r");
	if (f) {
		char l[256];
		if (fgets(l, sizeof l, f)) {
			l[strcspn(l, "\r\n ")] = 0;
			if (!strncmp(l, "http", 4)) snprintf(g_base, sizeof g_base, "%s%s", l, l[strlen(l) - 1] == '/' ? "" : "/");
		}
		fclose(f);
	}
	int b = 43, c = 1, cur = 1;
	int dummy = 0; (void)dummy;
	f = fopen(STATE_FILE, "r");
	if (f) {
		int rd = fscanf(f, "%99s %d %d %d %d %d %d %99s %d %d %d %d %d %d", pf, &b, &c, &cur, &g_night, &g_sizeIdx, &dummy, cf, &g_insecure, &g_layout, &g_bold, &g_theme, &g_appLang, &dummy);
		if (rd < 8) strcpy(pf, "-");
		if (rd < 13) g_appLang = 0;
		fclose(f);
	}
	f = fopen(DATA_DIR "/settings.txt", "r");
	if (f) {
		int a[9];
		if (fscanf(f, "%d %d %d %d %d %d %d %d %d", &a[0], &a[1], &a[2], &a[3], &a[4], &a[5], &a[6], &a[7], &a[8]) == 9) {
			g_night = a[0]; g_sizeIdx = a[1]; g_insecure = a[3]; g_layout = a[4]; g_bold = a[5]; g_theme = a[6]; g_appLang = a[7];
		}
		fclose(f);
	}
	f = fopen(DATA_DIR "/sessions.txt", "r");
	if (f) {
		char tag; long long lr;
		if (fscanf(f, " %c %lld", &tag, &lr) == 2 && tag == 'L') g_lastRead = lr;
		Sess s;
		while (g_nsess < MAX_SESS && fscanf(f, "%d %d %d %lld %lld", &s.b, &s.c, &s.v, &s.saved, &s.read) == 5)
			if (s.b >= 1 && s.b <= 73) g_sess[g_nsess++] = s;
		fclose(f);
	}
	if (g_sizeIdx < 0 || g_sizeIdx >= NSIZES) g_sizeIdx = 3;
	if (g_layout < 0 || g_layout > 2) g_layout = 2;
	if (g_theme < 0 || g_theme >= NTHEMES) g_theme = 0;
	if (g_appLang < 0 || g_appLang >= N_APP_LANGS) g_appLang = 0;
	if (b < 1 || b > 73) b = 43;
	g_book = b; g_chap = c; g_cur = cur;
	int i = find_installed(pf);
	if (i >= 0) set_primary(i);
	if (g_prim < 0) {
		for (int k = 0; k < g_ninst; k++) if (set_primary(k)) break;
	}
	if (g_prim >= 0 && strcmp(cf, "-")) set_compare(find_installed(cf));
	g_loading = 0;
}

#define MAX_SOURCES 4096
static void load_sources_file(const char *path)
{
	FILE *f = fopen(path, "r");
	if (!f) return;
	char l[600];
	while (g_nsrc < MAX_SOURCES && fgets(l, sizeof l, f)) {
		l[strcspn(l, "\r\n")] = 0;
		if (!l[0] || l[0] == '#') continue;
		char *fld[5]; int n = 0; char *p = l;
		while (n < 5) { fld[n++] = p; p = strchr(p, '|'); if (!p) break; *p++ = 0; }
		if (n < 5) continue;
		int dup = 0;
		for (int i = 0; i < g_nsrc; i++) if (!strcmp(g_src[i].file, fld[0])) { dup = 1; break; }
		if (dup) continue;
		Source *s = &g_src[g_nsrc++];
		snprintf(s->file, sizeof s->file, "%s", fld[0]);
		snprintf(s->lang, sizeof s->lang, "%s", fld[1]);
		snprintf(s->ver, sizeof s->ver, "%s", fld[2]);
		s->kb = atoi(fld[3]); s->popular = atoi(fld[4]);
	}
	fclose(f);
}

static void load_sources(void)
{
	if (!g_src) g_src = calloc(MAX_SOURCES, sizeof(Source));
	else memset(g_src, 0, MAX_SOURCES * sizeof(Source));
	g_nsrc = 0;
	load_sources_file("app0:data/versions.txt");
	load_sources_file(CUSTOM_SOURCES_FILE);
}

// ---- XML Parser

static long attr_val(const char *p, const char *end, const char *name)
{
	const char *gt = memchr(p, '>', end - p);
	if (!gt) return -1;
	int nl = (int)strlen(name);
	for (const char *q = p; q + nl + 2 < gt; q++) {
		if (strncasecmp(q, name, nl) || q[nl] != '=') continue;
		if (q > p && (isalnum((unsigned char)q[-1]) || q[-1] == '_' || q[-1] == ':' || q[-1] == '-')) continue;
		if (q[nl + 1] != '"' && q[nl + 1] != '\'') continue;
		if (!isdigit((unsigned char)q[nl + 2])) continue;
		return strtol(q + nl + 2, NULL, 10);
	}
	return -1;
}

static int attr_int(const char *p, const char *end, const char *name)
{
	long v = attr_val(p, end, name);
	return v < 0 ? 0 : (int)v;
}

static long attr_pick(const char *p, const char *end, const char *const *names)
{
	for (; *names; names++) { long v = attr_val(p, end, *names); if (v >= 0) return v; }
	return -1;
}

static int put_utf8(char *o, unsigned u)
{
	if (u < 0x80) { o[0] = (char)u; return 1; }
	if (u < 0x800) { o[0] = (char)(0xC0 | (u >> 6)); o[1] = (char)(0x80 | (u & 63)); return 2; }
	if (u < 0x10000) { o[0] = (char)(0xE0 | (u >> 12)); o[1] = (char)(0x80 | ((u >> 6) & 63)); o[2] = (char)(0x80 | (u & 63)); return 3; }
	o[0] = (char)(0xF0 | (u >> 18)); o[1] = (char)(0x80 | ((u >> 12) & 63)); o[2] = (char)(0x80 | ((u >> 6) & 63)); o[3] = (char)(0x80 | (u & 63)); return 4;
}

static char *bible_to_utf8(char *d, size_t *n)
{
	size_t len = *n;
	if (len >= 4 && (((unsigned char)d[0] == 0xFF && (unsigned char)d[1] == 0xFE) || ((unsigned char)d[0] == 0xFE && (unsigned char)d[1] == 0xFF))) {
		int be = (unsigned char)d[0] == 0xFE;
		char *o = malloc(len * 3 / 2 + 16);
		if (!o) return d;
		size_t k = 0;
		for (size_t i = 2; i + 1 < len; i += 2) {
			unsigned u = be ? ((unsigned)(unsigned char)d[i] << 8 | (unsigned char)d[i + 1]) : ((unsigned)(unsigned char)d[i + 1] << 8 | (unsigned char)d[i]);
			if (u >= 0xD800 && u < 0xDC00 && i + 3 < len) {
				unsigned lo = be ? ((unsigned)(unsigned char)d[i + 2] << 8 | (unsigned char)d[i + 3]) : ((unsigned)(unsigned char)d[i + 3] << 8 | (unsigned char)d[i + 2]);
				if (lo >= 0xDC00 && lo < 0xE000) { u = 0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00); i += 2; }
			}
			k += (size_t)put_utf8(o + k, u);
		}
		o[k] = 0; free(d); *n = k; return o;
	}
	int latin = 0;
	size_t hn = len < 300 ? len : 300;
	for (size_t i = 0; i + 10 < hn; i++) {
		if (!strncasecmp(d + i, "encoding=", 9)) {
			const char *v = d + i + 10;
			if (!strncasecmp(v, "iso-8859-1", 10) || !strncasecmp(v, "latin1", 6) || !strncasecmp(v, "windows-1252", 12) || !strncasecmp(v, "cp1252", 6) || !strncasecmp(v, "iso-8859-15", 11)) latin = 1;
			break;
		}
	}
	if (!latin) return d;
	static const unsigned cp1252[32] = {0x20AC,0x81,0x201A,0x0192,0x201E,0x2026,0x2020,0x2021,0x02C6,0x2030,0x0160,0x2039,0x0152,0x8D,0x017D,0x8F,
		0x90,0x2018,0x2019,0x201C,0x201D,0x2022,0x2013,0x2014,0x02DC,0x2122,0x0161,0x203A,0x0153,0x9D,0x017E,0x0178};
	size_t need = 0;
	char tmp[4];
	for (size_t i = 0; i < len; i++) { unsigned char c = (unsigned char)d[i]; need += c < 0x80 ? 1 : put_utf8(tmp, c < 0xA0 ? cp1252[c - 0x80] : c); }
	char *o = malloc(need + 8);
	if (!o) return d;
	size_t k = 0;
	for (size_t i = 0; i < len; i++) { unsigned char c = (unsigned char)d[i]; k += (size_t)put_utf8(o + k, c < 0x80 ? c : (c < 0xA0 ? cp1252[c - 0x80] : c)); }
	o[k] = 0; free(d); *n = k; return o;
}

static void clean_text(const char *s, const char *e, char *out, int cap)
{
	int o = 0, space = 1;
	while (s < e && o < cap - 8) {
		unsigned char ch = *s;
		const char *rep = NULL;
		unsigned cp = 0;
		if (ch == '<') { const char *gt = memchr(s, '>', e - s); s = gt ? gt + 1 : e; ch = ' '; rep = " "; }
		else if (ch == '&') {
			const char *sc = memchr(s, ';', e - s < 12 ? e - s : 12);
			if (sc) {
				if (!strncmp(s, "&amp;", 5)) rep = "&";
				else if (!strncmp(s, "&lt;", 4)) rep = "<";
				else if (!strncmp(s, "&gt;", 4)) rep = ">";
				else if (!strncmp(s, "&quot;", 6)) rep = "\"";
				else if (!strncmp(s, "&apos;", 6)) rep = "'";
				else if (s[1] == '#') cp = (s[2] == 'x' || s[2] == 'X') ? strtoul(s + 3, NULL, 16) : strtoul(s + 2, NULL, 10);
				if (rep || cp) s = sc + 1;
			}
			if (!rep && !cp) { rep = "&"; s++; }
		} else if (ch == 0xE2 && s + 2 < e && (unsigned char)s[1] == 0x80) {
			unsigned char t = s[2];
			rep = (t == 0x98 || t == 0x99) ? "'" : (t == 0x9C || t == 0x9D) ? "\"" : (t == 0x93 || t == 0x94) ? "-" : (t == 0xA6) ? "..." : NULL;
			if (rep) s += 3;
		} else if (ch == 0xC2 && s + 1 < e && (unsigned char)s[1] == 0xA0) { rep = " "; s += 2; }
		if (cp) {
			rep = cp == 0x2018 || cp == 0x2019 ? "'" : cp == 0x201C || cp == 0x201D ? "\"" : cp == 0x2013 || cp == 0x2014 ? "-" : NULL;
			if (!rep) {
				if (cp < 0x80) out[o++] = cp;
				else if (cp < 0x800) { out[o++] = 0xC0 | (cp >> 6); out[o++] = 0x80 | (cp & 63); }
				else if (cp < 0x10000) { out[o++] = 0xE0 | (cp >> 12); out[o++] = 0x80 | ((cp >> 6) & 63); out[o++] = 0x80 | (cp & 63); }
				else { out[o++] = 0xF0 | (cp >> 18); out[o++] = 0x80 | ((cp >> 12) & 63); out[o++] = 0x80 | ((cp >> 6) & 63); out[o++] = 0x80 | (cp & 63); }
				space = 0;
				continue;
			}
		}
		if (rep) {
			for (const char *r = rep; *r; r++) {
				if (*r == ' ') { if (!space) out[o++] = ' '; space = 1; }
				else { out[o++] = *r; space = 0; }
			}
			continue;
		}
		s++;
		if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') { if (!space) out[o++] = ' '; space = 1; }
		else { out[o++] = ch; space = 0; }
	}
	while (o > 0 && out[o - 1] == ' ') o--;
	out[o] = 0;
}

static int convert_xml(const char *x, size_t n, FILE *out, const char *lang, const char *ver)
{
	static char line[24000];
	static const char *const BA[] = {"bnumber", "number", "num", "n", "id", NULL};
	static const char *const NA[] = {"number", "num", "n", "id", NULL};
	const char *p = x, *end = x + n;
	char status[48] = "";
	size_t hn = n < 600 ? n : 600;
	for (size_t i = 0; i + 8 < hn; i++)
		if (!strncmp(x + i, "status=\"", 8)) {
			const char *s = x + i + 8, *q = memchr(s, '"', 47);
			if (q) { memcpy(status, s, q - s); status[q - s] = 0; }
			break;
		}
	fprintf(out, "#%s\t%s\t%s\n", lang, ver, status);
	int b = 0, c = 0, seqB = 0, seqC = 0, seqV = 0, bofs = 0, firstBook = 1, wrapq = -1, count = 0;
#define TAGIS(s) (nl == (int)sizeof(s) - 1 && !strncasecmp(nm, s, nl))
	while (p < end) {
		const char *lt = memchr(p, '<', end - p);
		if (!lt) break;
		p = lt + 1;
		if (p >= end || !isalpha((unsigned char)*p)) continue;
		const char *nm = p; int nl = 0;
		while (p + nl < end && isalpha((unsigned char)nm[nl])) nl++;
		if (nl >= end - p || !(nm[nl] == ' ' || nm[nl] == '>' || nm[nl] == '/' || nm[nl] == '\t' || nm[nl] == '\r' || nm[nl] == '\n')) continue;
		if (TAGIS("book") || TAGIS("b") || TAGIS("biblebook")) {
			long v = attr_pick(p, end, BA);
			seqB++;
			if (v < 0) v = seqB;
			else { if (firstBook && v == 0) bofs = 1; v += bofs; }
			firstBook = 0; b = (int)v; c = 0; seqC = 0;
		} else if (TAGIS("chapter") || TAGIS("c")) {
			long v = attr_pick(p, end, NA);
			seqC++; seqV = 0;
			c = v < 0 ? seqC : (int)v;
		} else if (TAGIS("verse") || TAGIS("v") || TAGIS("vers")) {
			long v = attr_pick(p, end, NA);
			seqV++;
			if (v < 0) v = seqV;
			const char *gt = memchr(p, '>', end - p);
			if (!gt) break;
			if (*(gt - 1) == '/') { p = gt; continue; }
			const char *t = gt + 1, *e = NULL;
			for (const char *q = t; q + 3 + nl <= end; q++)
				if (q[0] == '<' && q[1] == '/' && !strncasecmp(q + 2, nm, nl) && q[2 + nl] == '>') { e = q; break; }
			if (!e) break;
			clean_text(t, e, line, sizeof line);
			int ll = (int)strlen(line);
			if (wrapq < 0 && ll >= 2) wrapq = (line[0] == '"' && line[ll - 1] == '"' && !memchr(line + 1, '"', ll - 2)) ? 1 : 0;
			char *txt = line;
			if (wrapq == 1 && ll >= 2 && line[0] == '"' && line[ll - 1] == '"') { txt = line + 1; line[ll - 1] = 0; }
			if (b >= 1 && b <= 73 && c >= 1 && v >= 1 && txt[0]) { fprintf(out, "%d %d %d %s\n", b, c, (int)v, txt); count++; }
			p = e;
		}
	}
#undef TAGIS
	return count;
}

// ---- USFX Parser

static const char USFX_CODES[] = "GEN EXO LEV NUM DEU JOS JDG RUT 1SA 2SA 1KI 2KI 1CH 2CH EZR NEH EST JOB PSA PRO ECC SNG ISA JER LAM EZK DAN HOS JOL AMO OBA JON MIC NAM HAB ZEP HAG ZEC MAL MAT MRK LUK JHN ACT ROM 1CO 2CO GAL EPH PHP COL 1TH 2TH 1TI 2TI TIT PHM HEB JAS 1PE 2PE 1JN 2JN 3JN JUD REV TOB JDT WIS SIR BAR 1MA 2MA ";

static int is_usfx(const char *x, size_t n)
{
	size_t hn = n < 4096 ? n : 4096;
	for (size_t i = 0; i + 5 < hn; i++) if (!strncmp(x + i, "<usfx", 5)) return 1;
	return 0;
}

static void usfx_put(char *t, int *tl, int cap, char ch) { if (*tl < cap - 5) t[(*tl)++] = ch; }

static void usfx_cp(char *t, int *tl, int cap, unsigned cp)
{
	if (cp < 0x80) usfx_put(t, tl, cap, (char)cp);
	else if (cp < 0x800) { usfx_put(t, tl, cap, 0xC0 | (cp >> 6)); usfx_put(t, tl, cap, 0x80 | (cp & 63)); }
	else if (cp < 0x10000) { usfx_put(t, tl, cap, 0xE0 | (cp >> 12)); usfx_put(t, tl, cap, 0x80 | ((cp >> 6) & 63)); usfx_put(t, tl, cap, 0x80 | (cp & 63)); }
	else { usfx_put(t, tl, cap, 0xF0 | (cp >> 18)); usfx_put(t, tl, cap, 0x80 | ((cp >> 12) & 63)); usfx_put(t, tl, cap, 0x80 | ((cp >> 6) & 63)); usfx_put(t, tl, cap, 0x80 | (cp & 63)); }
}

static int usfx_flush(FILE *out, int b, int c, int v, char *t, int *tl, int *inv)
{
	int wrote = 0;
	while (*tl > 0 && t[*tl - 1] == ' ') (*tl)--;
	if (*inv && b >= 1 && c >= 1 && c <= 151 && v >= 1 && *tl > 0) { fprintf(out, "%d %d %d %.*s\n", b, c, v, *tl, t); wrote = 1; }
	*tl = 0; *inv = 0;
	return wrote;
}

static int convert_usfx(const char *x, size_t n, FILE *out, const char *lang, const char *ver)
{
	static char txt[8192];
	const char *p = x, *end = x + n;
	int b = 0, c = 0, v = 0, tl = 0, inv = 0, count = 0;
	fprintf(out, "#%s\t%s\tPublic Domain\n", lang, ver);
	while (p < end) {
		if (*p == '<') {
			const char *e = memchr(p, '>', end - p), *t = p + 1;
			if (!e) break;
			size_t tn = e - t;
			if (tn > 5 && !strncmp(t, "book ", 5)) {
				count += usfx_flush(out, b, c, v, txt, &tl, &inv);
				const char *q = t; b = 0; c = v = 0;
				while (q + 7 <= e && strncmp(q, "id=\"", 4)) q++;
				if (q + 7 <= e) for (int i = 0; i < 73; i++) if (!strncmp(q + 4, USFX_CODES + i * 4, 3)) { b = i + 1; break; }
			} else if (tn > 6 && !strncmp(t, "c id=\"", 6)) {
				count += usfx_flush(out, b, c, v, txt, &tl, &inv); c = atoi(t + 6); v = 0;
			} else if (tn > 6 && !strncmp(t, "v id=\"", 6)) {
				count += usfx_flush(out, b, c, v, txt, &tl, &inv); v = atoi(t + 6); inv = 1;
			} else if (tn >= 2 && !strncmp(t, "ve", 2) && (tn == 2 || t[2] == ' ' || t[2] == '/')) {
				count += usfx_flush(out, b, c, v, txt, &tl, &inv);
			} else if (tn >= 1 && (t[0] == 'f' || t[0] == 'x') && (tn == 1 || t[1] == ' ') && t[tn - 1] != '/') {
				char cl[5] = {'<', '/', t[0], '>', 0};
				const char *q = e;
				while (q + 4 <= end && strncmp(q, cl, 4)) q++;
				e = q + 4 <= end ? q + 3 : end - 1;
			} else if (inv && tn >= 1 && strchr("pqbdl", t[0]) && (tn == 1 || t[1] == ' ' || t[1] == '/')) {
				if (tl > 0 && txt[tl - 1] != ' ') usfx_put(txt, &tl, sizeof txt, ' ');
			}
			p = e + 1;
		} else if (!inv) {
			const char *lt = memchr(p, '<', end - p); p = lt ? lt : end;
		} else {
			unsigned char ch = *p;
			if (ch == '&') {
				const char *sc = memchr(p, ';', end - p < 10 ? end - p : 10);
				unsigned cp = 0;
				if (sc) {
					size_t en = sc - p - 1; const char *en0 = p + 1;
					if (en == 3 && !strncmp(en0, "amp", 3)) cp = '&';
					else if (en == 2 && !strncmp(en0, "lt", 2)) cp = '<';
					else if (en == 2 && !strncmp(en0, "gt", 2)) cp = '>';
					else if (en == 4 && !strncmp(en0, "quot", 4)) cp = '"';
					else if (en == 4 && !strncmp(en0, "apos", 4)) cp = '\'';
					else if (en > 1 && en0[0] == '#') cp = (en0[1] == 'x' || en0[1] == 'X') ? (unsigned)strtoul(en0 + 2, NULL, 16) : (unsigned)strtoul(en0 + 1, NULL, 10);
				}
				if (cp) { usfx_cp(txt, &tl, sizeof txt, cp); p = sc + 1; continue; }
				usfx_put(txt, &tl, sizeof txt, '&');
			} else if (ch == ' ' || ch == '\n' || ch == '\r' || ch == '\t') {
				if (tl > 0 && txt[tl - 1] != ' ') usfx_put(txt, &tl, sizeof txt, ' ');
			} else usfx_put(txt, &tl, sizeof txt, (char)ch);
			p++;
		}
	}
	count += usfx_flush(out, b, c, v, txt, &tl, &inv);
	return count;
}

// ---- OSIS & Zefania Parser
static const char *OSIS_IDS[73] = {
	"Gen","Exod","Lev","Num","Deut","Josh","Judg","Ruth","1Sam","2Sam","1Kgs","2Kgs","1Chr","2Chr","Ezra","Neh","Esth",
	"Job","Ps","Prov","Eccl","Song","Isa","Jer","Lam","Ezek","Dan","Hos","Joel","Amos","Obad","Jonah","Mic","Nah","Hab",
	"Zeph","Hag","Zech","Mal","Matt","Mark","Luke","John","Acts","Rom","1Cor","2Cor","Gal","Eph","Phil","Col","1Thess",
	"2Thess","1Tim","2Tim","Titus","Phlm","Heb","Jas","1Pet","2Pet","1John","2John","3John","Jude","Rev",
	"Tob","Jdt","Wis","Sir","Bar","1Macc","2Macc"
};

static int osis_book_num(const char *s, int len)
{
	for (int i = 0; i < 73; i++) {
		if ((int)strlen(OSIS_IDS[i]) == len && !strncasecmp(s, OSIS_IDS[i], len)) return i + 1;
	}
	if (len == 3) {
		for (int i = 0; i < 73; i++) if (!strncasecmp(s, USFX_CODES + i * 4, 3)) return i + 1;
	}
	return 0;
}

static int parse_osis_ref(const char *id, int *ob, int *oc, int *ov)
{
	const char *d1 = strchr(id, '.');
	if (!d1) return 0;
	int b = osis_book_num(id, (int)(d1 - id));
	if (!b) return 0;
	const char *d2 = strchr(d1 + 1, '.');
	if (!d2) return 0;
	int c = atoi(d1 + 1), v = atoi(d2 + 1);
	if (c < 1 || c > 151 || v < 1) return 0;
	*ob = b; *oc = c; *ov = v;
	return 1;
}

static int is_osis(const char *x, size_t n)
{
	size_t hn = n < 4096 ? n : 4096;
	for (size_t i = 0; i + 5 < hn; i++) if (!strncmp(x + i, "<osis", 5)) return 1;
	return 0;
}

static int is_zefania(const char *x, size_t n)
{
	size_t hn = n < 4096 ? n : 4096;
	for (size_t i = 0; i + 9 < hn; i++) if (!strncasecmp(x + i, "<XMLBIBLE", 9) || !strncasecmp(x + i, "<BIBLEBOOK", 10)) return 1;
	return 0;
}

static int convert_osis(const char *x, size_t n, FILE *out, const char *lang, const char *ver)
{
	static char txt[8192];
	const char *p = x, *end = x + n;
	int b = 0, c = 0, v = 0, tl = 0, inv = 0, count = 0;
	fprintf(out, "#%s\t%s\tPublic Domain\n", lang, ver);
	while (p < end) {
		if (*p == '<') {
			const char *e = memchr(p, '>', end - p), *t = p + 1;
			if (!e) break;
			size_t tn = (size_t)(e - t);
			if (tn >= 6 && !strncmp(t, "verse ", 6)) {
				const char *eid = NULL, *oid = NULL;
				for (const char *q = t; q + 5 < e; q++) {
					if (!strncmp(q, "eID=\"", 5)) eid = q + 5;
					else if (!strncmp(q, "osisID=\"", 8)) oid = q + 8;
					else if (!oid && !strncmp(q, "sID=\"", 5)) oid = q + 5;
				}
				if (eid) {
					count += usfx_flush(out, b, c, v, txt, &tl, &inv);
				} else if (oid) {
					count += usfx_flush(out, b, c, v, txt, &tl, &inv);
					char ref[48]; int ri = 0;
					while (oid < e && *oid != '"' && *oid != ' ' && ri < 46) ref[ri++] = *oid++;
					ref[ri] = 0;
					if (parse_osis_ref(ref, &b, &c, &v)) inv = 1;
				}
			} else if (tn >= 6 && !strncmp(t, "/verse", 6)) {
				count += usfx_flush(out, b, c, v, txt, &tl, &inv);
			} else if (tn >= 4 && !strncmp(t, "note", 4) && (tn == 4 || t[4] == ' ') && t[tn - 1] != '/') {
				const char *q = e;
				while (q + 7 <= end && strncmp(q, "</note>", 7)) q++;
				e = (q + 7 <= end) ? q + 6 : end - 1;
			}
			p = e + 1;
		} else if (!inv) {
			const char *lt = memchr(p, '<', end - p); p = lt ? lt : end;
		} else {
			unsigned char ch = *p;
			if (ch == '&') {
				const char *sc = memchr(p, ';', end - p < 10 ? end - p : 10);
				unsigned cp = 0;
				if (sc) {
					size_t en = (size_t)(sc - p - 1); const char *en0 = p + 1;
					if (en == 3 && !strncmp(en0, "amp", 3)) cp = '&';
					else if (en == 2 && !strncmp(en0, "lt", 2)) cp = '<';
					else if (en == 2 && !strncmp(en0, "gt", 2)) cp = '>';
					else if (en == 4 && !strncmp(en0, "quot", 4)) cp = '"';
					else if (en == 4 && !strncmp(en0, "apos", 4)) cp = '\'';
					else if (en > 1 && en0[0] == '#') cp = (en0[1] == 'x' || en0[1] == 'X') ? (unsigned)strtoul(en0 + 2, NULL, 16) : (unsigned)strtoul(en0 + 1, NULL, 10);
				}
				if (cp) { usfx_cp(txt, &tl, sizeof txt, cp); p = sc + 1; continue; }
				usfx_put(txt, &tl, sizeof txt, '&');
			} else if (ch == ' ' || ch == '\n' || ch == '\r' || ch == '\t') {
				if (tl > 0 && txt[tl - 1] != ' ') usfx_put(txt, &tl, sizeof txt, ' ');
			} else usfx_put(txt, &tl, sizeof txt, (char)ch);
			p++;
		}
	}
	count += usfx_flush(out, b, c, v, txt, &tl, &inv);
	return count;
}

static int convert_zefania(const char *x, size_t n, FILE *out, const char *lang, const char *ver)
{
	static char line[24000];
	const char *p = x, *end = x + n;
	fprintf(out, "#%s\t%s\tPublic Domain\n", lang, ver);
	int b = 0, c = 0, count = 0, seqB = 0, seqC = 0, seqV = 0;
	while (p < end) {
		const char *lt = memchr(p, '<', end - p);
		if (!lt) break;
		p = lt + 1;
		if (!strncasecmp(p, "BIBLEBOOK", 9) && isspace((unsigned char)p[9])) { b = attr_int(p, end, "bnumber"); seqB++; if (!b) b = seqB; seqC = 0; }
		else if (!strncasecmp(p, "CHAPTER", 7) && isspace((unsigned char)p[7])) { c = attr_int(p, end, "cnumber"); seqC++; seqV = 0; if (!c) c = seqC; }
		else if (!strncasecmp(p, "VERS", 4) && isspace((unsigned char)p[4])) {
			int v = attr_int(p, end, "vnumber");
			seqV++; if (!v) v = seqV;
			const char *gt = memchr(p, '>', end - p);
			if (!gt) break;
			if (*(gt - 1) == '/') { p = gt; continue; }
			const char *t = gt + 1, *e = NULL;
			for (const char *q = t; q + 7 <= end; q++)
				if (*q == '<' && !strncasecmp(q, "</VERS>", 7)) { e = q; break; }
			if (!e) break;
			clean_text(t, e, line, sizeof line);
			if (b >= 1 && b <= 73 && c >= 1 && c <= 151 && v >= 1 && line[0]) {
				fprintf(out, "%d %d %d %s\n", b, c, v, line); count++;
			}
			p = e + 7;
		}
	}
	return count;
}

static void src_base(const Source *s, char *out, int sz)
{
	char tmp[420];
	const char *bn = strrchr(s->file, '/');
	if (!bn) snprintf(tmp, sizeof tmp, "%s", s->file);
	else {
		bn++;
		const char *fold = NULL; int fl = 0;

		if (!strncasecmp(bn, "bible.", 6) || !strncasecmp(bn, "bibles.", 7)) {
			const char *gh = strstr(s->file, "githubusercontent.com/");
			int segs = 0;
			if (gh) for (const char *q = gh + 22; q < bn; q++) if (*q == '/') segs++;
			if (gh && segs <= 3) {
				const char *r = strchr(gh + 22, '/');
				const char *re = r ? strchr(r + 1, '/') : NULL;
				if (r && re) { fold = r + 1; fl = (int)(re - r - 1); }
			} else {
				const char *e = bn - 1, *f = e;
				while (f > s->file && f[-1] != '/') f--;
				if (e > f && !strchr(f, ':')) { fold = f; fl = (int)(e - f); }
			}
		}
		if (fold) snprintf(tmp, sizeof tmp, "%.*s_%s", fl, fold, bn);
		else snprintf(tmp, sizeof tmp, "%s", bn);
	}

	int o = 0;
	for (const char *p = tmp; *p && o < sz - 1; p++) {
		unsigned char c = (unsigned char)*p;
		if (c == '%' && isxdigit((unsigned char)p[1]) && isxdigit((unsigned char)p[2])) { out[o++] = '_'; p += 2; }
		else out[o++] = (isalnum(c) || c == '-' || c == '_' || c == '.') ? (char)c : '_';
	}
	out[o] = 0;
}

// ---- Networking
static int g_netInit;
static char g_netmem[512 * 1024];

static int net_up(void)
{
	if (g_netInit) return 1;
	sceSysmoduleLoadModule(SCE_SYSMODULE_NET);
	sceSysmoduleLoadModule(SCE_SYSMODULE_HTTPS);
	SceNetInitParam np = {g_netmem, sizeof g_netmem, 0};
	if (sceNetInit(&np) < 0) return 0;
	sceNetCtlInit();
	sceSslInit(300 * 1024);
	sceHttpInit(40 * 1024);
	g_netInit = 1;
	return 1;
}

static int wifi_ok(void)
{
	int st = 0;
	return net_up() && sceNetCtlInetGetState(&st) >= 0 && st == SCE_NETCTL_STATE_CONNECTED;
}

static int accept_cert_cb(unsigned int verifyEsrr, void *const sslCert[], int certNum, void *userArg) { return 0; }

static int vbio_write(BIO *b, const char *in, int len) { return sceNetSend((int)(intptr_t)b->ptr, in, len, 0); }
static int vbio_read(BIO *b, char *out, int len) { return sceNetRecv((int)(intptr_t)b->ptr, out, len, 0); }
static long vbio_ctrl(BIO *b, int cmd, long num, void *ptr) { return cmd == BIO_CTRL_FLUSH ? 1 : 0; }
static int vbio_new(BIO *b) { b->init = 1; return 1; }
static int vbio_free(BIO *b) { return 1; }
static BIO_METHOD g_vbio = { BIO_TYPE_SOCKET, "vitanet", vbio_write, vbio_read, NULL, NULL, vbio_ctrl, vbio_new, vbio_free, NULL };

static int fetch_openssl(const char *url, char **out, size_t *outlen, int (*prog)(size_t, size_t))
{
	static int sslInit = 0;
	if (!sslInit) { SSL_library_init(); SSL_load_error_strings(); sslInit = 1; }
	char cur[512];
	snprintf(cur, sizeof cur, "%s", url);
	for (int hop = 0; hop < 5; hop++) {
		if (strncmp(cur, "https://", 8) != 0) return -1;
		const char *hp = cur + 8, *sl = strchr(hp, '/');
		char host[128], path[384];
		if (sl) {
			size_t hl = (size_t)(sl - hp);
			if (hl >= sizeof host) hl = sizeof host - 1;
			memcpy(host, hp, hl); host[hl] = 0;
			snprintf(path, sizeof path, "%s", sl);
		} else {
			snprintf(host, sizeof host, "%s", hp);
			strcpy(path, "/");
		}
		SceNetInAddr addr;
		if (sceNetInetPton(SCE_NET_AF_INET, host, &addr) <= 0) {
			int rid = sceNetResolverCreate("vbres", NULL, 0);
			if (rid < 0) return rid;
			int rr = sceNetResolverStartNtoa(rid, host, &addr, 0, 0, 0);
			sceNetResolverDestroy(rid);
			if (rr < 0) return rr;
		}
		int sock = sceNetSocket("vbhttps", SCE_NET_AF_INET, SCE_NET_SOCK_STREAM, 0);
		if (sock < 0) return sock;
		SceNetSockaddrIn sa;
		memset(&sa, 0, sizeof sa);
		sa.sin_len = sizeof sa;
		sa.sin_family = SCE_NET_AF_INET;
		sa.sin_port = sceNetHtons(443);
		sa.sin_addr = addr;
		int cr = sceNetConnect(sock, (SceNetSockaddr *)&sa, sizeof sa);
		if (cr < 0) { sceNetSocketClose(sock); return cr; }
		SSL_CTX *ctx = SSL_CTX_new(SSLv23_client_method());
		if (!ctx) { sceNetSocketClose(sock); return -11; }
		SSL_CTX_set_verify(ctx, SSL_VERIFY_NONE, NULL);
		SSL *ssl = SSL_new(ctx);
		BIO *bio = BIO_new(&g_vbio);
		bio->ptr = (void *)(intptr_t)sock;
		SSL_set_bio(ssl, bio, bio);
		SSL_set_tlsext_host_name(ssl, host);
		if (SSL_connect(ssl) <= 0) { SSL_free(ssl); SSL_CTX_free(ctx); sceNetSocketClose(sock); return -12; }
		char req[640];
		int rn = snprintf(req, sizeof req, "GET %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: VitaBible/1.0\r\nConnection: close\r\n\r\n", path, host);
		SSL_write(ssl, req, rn);
		size_t cap = 65536, len = 0;
		char *buf = malloc(cap);
		if (!buf) { SSL_free(ssl); SSL_CTX_free(ctx); sceNetSocketClose(sock); return -1; }
		int hdrEnd = -1, st = 0;
		size_t cl = 0;
		char redir[512] = "";
		while (1) {
			if (len + 32768 + 1 > cap) {
				cap *= 2;
				char *nb = realloc(buf, cap);
				if (!nb) { free(buf); SSL_free(ssl); SSL_CTX_free(ctx); sceNetSocketClose(sock); return -1; }
				buf = nb;
			}
			int n = SSL_read(ssl, buf + len, 32768);
			if (n <= 0) break;
			len += n;
			buf[len] = 0;
			if (hdrEnd < 0) {
				char *e = strstr(buf, "\r\n\r\n");
				if (e) {
					hdrEnd = (int)(e - buf) + 4;
					char *sp = strchr(buf, ' ');
					if (sp) st = atoi(sp + 1);
					for (char *p = buf; p < e; ) {
						char *nl = strstr(p, "\r\n");
						if (!nl) nl = e;
						if (!strncasecmp(p, "Content-Length:", 15)) cl = (size_t)atol(p + 15);
						else if (!strncasecmp(p, "Location:", 9)) {
							char *v = p + 9;
							while (v < nl && *v == ' ') v++;
							size_t ll = (size_t)(nl - v);
							if (ll >= sizeof redir) ll = sizeof redir - 1;
							memcpy(redir, v, ll); redir[ll] = 0;
						}
						p = nl + 2;
					}
					if ((st == 301 || st == 302 || st == 307 || st == 308) && redir[0]) break;
				}
			}
			if (hdrEnd >= 0 && prog && prog(len - (size_t)hdrEnd, cl)) {
				free(buf); SSL_free(ssl); SSL_CTX_free(ctx); sceNetSocketClose(sock); return -999;
			}
		}
		SSL_free(ssl);
		SSL_CTX_free(ctx);
		sceNetSocketClose(sock);
		if ((st == 301 || st == 302 || st == 307 || st == 308) && redir[0]) {
			free(buf);
			snprintf(cur, sizeof cur, "%s", redir);
			continue;
		}
		if (hdrEnd < 0) { free(buf); return -1; }
		if (st != 200) { free(buf); return -st; }
		size_t bodyLen = len - (size_t)hdrEnd;
		memmove(buf, buf + hdrEnd, bodyLen);
		buf[bodyLen] = 0;
		*out = buf; *outlen = bodyLen;
		return 0;
	}
	return -1;
}

static int fetch(const char *url, char **out, size_t *outlen, int (*prog)(size_t, size_t), int insecure)
{
	*out = NULL; *outlen = 0;
	int tmpl = sceHttpCreateTemplate("VitaBible/1.0", 1, 1);
	if (tmpl < 0) return fetch_openssl(url, out, outlen, prog);
	sceHttpSetAutoRedirect(tmpl, 1);
	if (insecure) {
		sceHttpsDisableOption(SCE_HTTPS_FLAG_SERVER_VERIFY | SCE_HTTPS_FLAG_CN_CHECK |
			SCE_HTTPS_FLAG_NOT_AFTER_CHECK | SCE_HTTPS_FLAG_NOT_BEFORE_CHECK | SCE_HTTPS_FLAG_KNOWN_CA_CHECK);
		sceHttpsSetSslCallback(tmpl, accept_cert_cb, NULL);
	}
	int conn = sceHttpCreateConnectionWithURL(tmpl, url, 0), req = -1, rc = 0;
	char *buf = NULL; size_t len = 0, cap = 0;
	if (conn < 0) { rc = conn; goto done; }
	req = sceHttpCreateRequestWithURL(conn, 0, url, 0);
	if (req < 0) { rc = req; goto done; }
	rc = sceHttpSendRequest(req, NULL, 0);
	if (rc < 0) goto done;
	int st = 0;
	sceHttpGetStatusCode(req, &st);
	if (st != 200) { rc = -st; goto done; }
	unsigned long long cl = 0;
	if (sceHttpGetResponseContentLength(req, &cl) < 0) cl = 0;
	cap = cl ? (size_t)cl + 16 : 8u * 1024 * 1024;
	buf = malloc(cap);
	if (!buf) { rc = -1; goto done; }
	while (1) {
		if (len + 65536 + 1 > cap) { cap *= 2; char *nb = realloc(buf, cap); if (!nb) { rc = -1; goto done; } buf = nb; }
		int n = sceHttpReadData(req, buf + len, 65536);
		if (n < 0) { rc = n; goto done; }
		if (n == 0) break;
		len += n;
		if (prog && prog(len, (size_t)cl)) { rc = -999; goto done; }
	}
	buf[len] = 0;
	*out = buf; *outlen = len; buf = NULL;
done:
	free(buf);
	if (req >= 0) sceHttpDeleteRequest(req);
	if (conn >= 0) sceHttpDeleteConnection(conn);
	sceHttpDeleteTemplate(tmpl);
	if (rc != 0 && rc != -999 && rc != -404) {
		return fetch_openssl(url, out, outlen, prog);
	}
	return rc;
}

static char g_progTitle[120];
static int g_progIdx, g_progTotal;
static int progress_cb(size_t got, size_t total)
{
	SceCtrlData p;
	sceCtrlPeekBufferPositive(0, &p, 1);
	begin_frame();
	bars("Downloading", NULL, "{O} Cancel");
	rrect_outline(40, 140, SCR_W - 80, 210, 20, col_border(), col_card());
	char t[160];
	snprintf(t, sizeof t, "(%d/%d) %s", g_progIdx, g_progTotal, g_progTitle);
	trunc_fit(t, 1.1f, SCR_W - 140);
	text_b(70, 194, col_fg(), 1.1f, t);
	rrect(70, 232, SCR_W - 140, 20, 10, col_surf());
	int barMax = SCR_W - 140;
	int w = total ? (int)((double)barMax * (double)got / (double)total) : (int)((got / 40000) % barMax);
	if (w > barMax) w = barMax;
	if (w > 0) rrect(70, 232, w, 20, 10, col_acc());
	snprintf(t, sizeof t, "%d KB%s", (int)(got / 1024), total ? "" : " (size unknown)");
	text(70, 294, col_dim(), 0.95f, t);
	end_frame();
	return (p.buttons & SCE_CTRL_CIRCLE) ? 1 : 0;
}

static void set_clocks(int fast)
{
	scePowerSetArmClockFrequency(fast ? 444 : 333);
	scePowerSetBusClockFrequency(fast ? 222 : 222);
	scePowerSetGpuClockFrequency(222);
	scePowerSetGpuXbarClockFrequency(166);
}

static void go_home(void);
static void download_selected(void)
{
	int count = 0, kb = 0;
	for (int i = 0; i < g_nsrc; i++) if (g_src[i].sel) { count++; kb += g_src[i].kb; }
	if (!count) { message_box("Nothing selected.", "Press X on a version to tick it first.", 0); return; }
	char l1[120], l2[120];
	snprintf(l1, sizeof l1, "Download %d version%s (about %d MB)?", count, count == 1 ? "" : "s", kb / 1024 + 1);
	if (!message_box(l1, "Needs Wi-Fi. Files are stored on your Vita for offline use.", 1)) return;
	if (!wifi_ok()) { message_box("No Wi-Fi connection.", "Connect to Wi-Fi in Settings, then try again.", 0); return; }
	int done = 0, idx = 0;
	char lastBase[96] = "";
	g_progTotal = count;
	set_clocks(1);
	for (int i = 0; i < g_nsrc; i++) {
		if (!g_src[i].sel) continue;
		Source *s = &g_src[i];
		g_progIdx = ++idx;
		snprintf(g_progTitle, sizeof g_progTitle, "%s %s", s->lang, s->ver);
		char url[400], *data; size_t len;
		if (!strncmp(s->file, "http", 4)) snprintf(url, sizeof url, "%s", s->file);
		else snprintf(url, sizeof url, "%s%s", g_base, s->file);
		progress_cb(0, 0);
		int rc = fetch(url, &data, &len, progress_cb, g_insecure);
		if (rc != 0 && rc != -999 && rc != -404 && !g_insecure) {
			snprintf(l2, sizeof l2, "Error 0x%08X. Retry without certificate verification?", (unsigned)rc);
			if (message_box("Secure connection failed.", l2, 1)) {
				g_insecure = 1;
				rc = fetch(url, &data, &len, progress_cb, 1);
			}
		}
		if (rc == -999) { message_box("Cancelled.", NULL, 0); break; }
		if (rc != 0) {
			snprintf(l1, sizeof l1, "Failed: %s %s", s->lang, s->ver);
			snprintf(l2, sizeof l2, rc < 0 && rc > -1000 ? "HTTP/err %d" : "Error 0x%08X", rc < 0 && rc > -1000 ? -rc : (unsigned)rc);
			if (!message_box(l1, l2, 0)) break;
			continue;
		}
		data = bible_to_utf8(data, &len);
		char path[200], base[96];
		src_base(s, base, sizeof base);
		int bl = strlen(base);
		if (bl > 4) strcpy(base + bl - 4, ".txt");
		snprintf(path, sizeof path, DATA_DIR "/%s", base);
		FILE *f = fopen(path, "w");
		int verses = 0;
		if (f) {
			if (is_usfx(data, len)) verses = convert_usfx(data, len, f, s->lang, s->ver);
			else if (is_osis(data, len)) verses = convert_osis(data, len, f, s->lang, s->ver);
			else if (is_zefania(data, len)) verses = convert_zefania(data, len, f, s->lang, s->ver);
			else verses = convert_xml(data, len, f, s->lang, s->ver);
			fclose(f);
		}
		free(data);
		if (verses < 1000) {
			if (f) sceIoRemove(path);
			snprintf(l1, sizeof l1, "Unsupported file: %s %s", s->lang, s->ver);
			if (!message_box(l1, "(not a standard Bible XML file)", 0)) break;
			continue;
		}
		snprintf(lastBase, sizeof lastBase, "%s", base);
		s->sel = 0;
		done++;
	}
	set_clocks(0);
	scan_installed();
	if (g_ninst > 0) {
		int idxPrim = lastBase[0] ? find_installed(lastBase) : -1;
		if (g_prim < 0 || idxPrim >= 0) {
			if (idxPrim < 0 || !set_primary(idxPrim)) {
				for (int k = 0; k < g_ninst; k++) if (set_primary(k)) break;
			}
			if (g_prim >= 0) wrap_chapter();
		}
	}
	if (done > 0) save_all();
	snprintf(l1, sizeof l1, "Installed %d version%s.", done, done == 1 ? "" : "s");
	if (done > 0) {
		g_setupHasBack = 1;
		int ch = choice_box(l1, "You can read offline now. Continue to the app?", "{X} Continue to App", "{S} Download More", NULL);
		if (ch == 1) go_home();
	} else {
		message_box(l1, "No Bible was installed.", 0);
	}
}

// ---- List Models
static int *g_vidx; static int g_nv;
static char **g_langs; static int *g_langCnt; static int g_nlangs;
static int g_curLang = -1;
static char g_curLangName[48];

static int src_match(const Source *s)
{
	if (!g_filter[0]) return 1;
	char lf[64]; snprintf(lf, sizeof lf, "%s", g_filter); lower_str(lf);
	char t[120]; snprintf(t, sizeof t, "%s %s", s->lang, s->ver);
	return ci_find(t, lf);
}

static void build_langs(void)
{
	for (int i = 0; i < g_nlangs; i++) free(g_langs[i]);
	free(g_langs); free(g_langCnt);
	g_langs = calloc(g_nsrc + 2, sizeof(char *)); g_langCnt = calloc(g_nsrc + 2, sizeof(int)); g_nlangs = 0;
	int pop = 0;
	for (int i = 0; i < g_nsrc; i++) if (g_src[i].popular && src_match(&g_src[i])) pop++;
	g_langs[g_nlangs] = strdup("Popular"); g_langCnt[g_nlangs++] = pop;
	for (int i = 0; i < g_nsrc; i++) {
		if (!src_match(&g_src[i])) continue;
		int k;
		for (k = 1; k < g_nlangs; k++) if (!strcmp(g_langs[k], g_src[i].lang)) break;
		if (k == g_nlangs) { g_langs[g_nlangs] = strdup(g_src[i].lang); g_langCnt[g_nlangs++] = 0; }
		g_langCnt[k]++;
	}
}

static void sync_cur_lang_idx(void)
{
	if (!g_curLangName[0]) { g_curLang = -1; return; }
	for (int k = 1; k < g_nlangs; k++) {
		if (g_langs[k] && !strcmp(g_langs[k], g_curLangName)) { g_curLang = k; return; }
	}
	g_curLang = -1;
}

static void build_vers(void)
{
	free(g_vidx);
	g_vidx = calloc(g_nsrc + 1, sizeof(int)); g_nv = 0;
	for (int i = 0; i < g_nsrc; i++) {
		if (!src_match(&g_src[i])) continue;
		if (g_curLangName[0]) {
			if (!strcmp(g_src[i].lang, g_curLangName)) g_vidx[g_nv++] = i;
		} else {
			if (g_src[i].popular) g_vidx[g_nv++] = i;
		}
	}
	if (g_nv == 0 && g_filter[0]) {
		for (int i = 0; i < g_nsrc; i++) {
			if (src_match(&g_src[i])) g_vidx[g_nv++] = i;
		}
	}
}

static int count_sel(void) { int n = 0; for (int i = 0; i < g_nsrc; i++) n += g_src[i].sel; return n; }

// ---- Discover Sources
typedef struct {
	char full[96], branch[32], desc[140];
	int stars, matchCnt, rel, forks, added;
	char matchPreview[140];
} GhRepo;
static GhRepo g_baseRepos[16];
static int g_nbaseRepos = 0;
static GhRepo g_repos[28];
static int g_nrepos = 0;
static char g_discQuery[64] = "";
static char g_discStatus[140] = "";
static int g_setupSel = 0;

static void draw_bot_bar(const char *left, const char *center, const char *right, int rightAcc);

static int gh_is_repo_added(const char *full)
{
	FILE *f = fopen(CUSTOM_SOURCES_FILE, "r");
	if (!f) return 0;
	char line[256], want[120];
	snprintf(want, sizeof want, "#REPO %s", full);
	int found = 0;
	while (fgets(line, sizeof line, f)) {
		line[strcspn(line, "\r\n")] = 0;
		if (!strcmp(line, want)) { found = 1; break; }
	}
	fclose(f);
	return found;
}

static void gh_refresh_added(void)
{
	for (int i = 0; i < g_nrepos; i++) g_repos[i].added = 0;
	FILE *f = fopen(CUSTOM_SOURCES_FILE, "r");
	if (!f) return;
	char line[256];
	while (fgets(line, sizeof line, f)) {
		line[strcspn(line, "\r\n")] = 0;
		if (strncmp(line, "#REPO ", 6)) continue;
		for (int i = 0; i < g_nrepos; i++) if (!strcmp(line + 6, g_repos[i].full)) g_repos[i].added = 1;
	}
	fclose(f);
}

static void gh_sort_repos(void)
{

	for (int i = 1; i < g_nrepos; i++) {
		GhRepo k = g_repos[i];
		int j = i - 1;
		while (j >= 0) {
			GhRepo *q = &g_repos[j];
			int worse = q->rel != k.rel ? q->rel < k.rel : q->matchCnt != k.matchCnt ? q->matchCnt < k.matchCnt
				: q->stars != k.stars ? q->stars < k.stars : q->forks < k.forks;
			if (!worse) break;
			g_repos[j + 1] = g_repos[j];
			j--;
		}
		g_repos[j + 1] = k;
	}
}

static void gh_remove_repo(const char *full)
{
	FILE *f = fopen(CUSTOM_SOURCES_FILE, "r");
	if (!f) return;
	char tmpPath[200];
	snprintf(tmpPath, sizeof tmpPath, DATA_DIR "/custom_sources.tmp");
	FILE *out = fopen(tmpPath, "w");
	if (!out) { fclose(f); return; }
	char line[420], want[120];
	snprintf(want, sizeof want, "#REPO %s", full);
	int skip = 0;
	while (fgets(line, sizeof line, f)) {
		char clean[420]; snprintf(clean, sizeof clean, "%s", line);
		clean[strcspn(clean, "\r\n")] = 0;
		if (!strncmp(clean, "#REPO ", 6)) skip = !strcmp(clean, want);
		if (!skip) fputs(line, out);
	}
	fclose(f); fclose(out);
	sceIoRemove(CUSTOM_SOURCES_FILE);
	FILE *fi = fopen(tmpPath, "r"), *fo = fopen(CUSTOM_SOURCES_FILE, "w");
	if (fi && fo) { while (fgets(line, sizeof line, fi)) fputs(line, fo); }
	if (fi) fclose(fi);
	if (fo) fclose(fo);
	sceIoRemove(tmpPath);
	load_sources();
	build_langs();
}

static const char *json_skip_ws(const char *p) { while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++; return p; }

static const char *json_read_str(const char *p, char *out, int outsz)
{
	if (*p != '"') { if (outsz > 0) out[0] = 0; return p; }
	p++;
	int o = 0;
	while (*p && *p != '"') {
		if (*p == '\\' && p[1]) {
			p++;
			char ch = *p;
			if (ch == 'n' || ch == 'r' || ch == 't') ch = ' ';
			else if (ch == 'u' && p[1] && p[2] && p[3] && p[4]) { p += 4; ch = ' '; }
			if (o < outsz - 1) out[o++] = ch;
		} else {
			if (o < outsz - 1) out[o++] = *p;
		}
		p++;
	}
	if (*p == '"') p++;
	if (outsz > 0) out[o] = 0;
	return p;
}

static const char *json_find_key_in_obj(const char *obj, const char *objEnd, const char *key)
{
	int kl = (int)strlen(key);
	int depth = 0, inStr = 0;
	for (const char *p = obj; p < objEnd; p++) {
		if (inStr) {
			if (*p == '\\' && p + 1 < objEnd) { p++; continue; }
			if (*p == '"') inStr = 0;
			continue;
		}
		if (*p == '{' || *p == '[') { depth++; continue; }
		if (*p == '}' || *p == ']') { depth--; if (depth <= 0) break; continue; }
		if (*p == '"') {
			if (depth == 1 && p + kl + 2 < objEnd && !strncmp(p + 1, key, kl) && p[kl + 1] == '"') {
				const char *q = json_skip_ws(p + kl + 2);
				if (*q == ':') return json_skip_ws(q + 1);
			}
			inStr = 1;
		}
	}
	return NULL;
}

static const char *json_obj_end(const char *p, const char *end)
{
	int depth = 0, inStr = 0;
	for (; p < end; p++) {
		if (inStr) {
			if (*p == '\\' && p + 1 < end) { p++; continue; }
			if (*p == '"') inStr = 0;
			continue;
		}
		if (*p == '"') inStr = 1;
		else if (*p == '{') depth++;
		else if (*p == '}') { depth--; if (depth == 0) return p + 1; }
	}
	return end;
}

static void url_encode_path(const char *in, char *out, int outsz)
{
	int o = 0;
	for (const char *p = in; *p && o < outsz - 4; p++) {
		unsigned char c = (unsigned char)*p;
		if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~' || c == '/') out[o++] = (char)c;
		else o += snprintf(out + o, outsz - o, "%%%02X", c);
	}
	out[o] = 0;
}

static void url_encode_query(const char *in, char *out, int outsz)
{
	int o = 0;
	for (const char *p = in; *p && o < outsz - 4; p++) {
		unsigned char c = (unsigned char)*p;
		if (isalnum(c) || c == '-' || c == '_' || c == '.') out[o++] = (char)c;
		else if (c == ' ') out[o++] = '+';
		else o += snprintf(out + o, outsz - o, "%%%02X", c);
	}
	out[o] = 0;
}

static void draw_loading_modal(const char *l1, const char *l2)
{
	begin_frame();
	vita2d_draw_rectangle(0, 0, SCR_W, SCR_H, RGBA8(0, 0, 0, 90));
	rrect_outline(210, 180, 540, 160, 22, col_border(), col_card());
	char t1[160]; snprintf(t1, sizeof t1, "%s", l1 ? l1 : "");
	trunc_fit_b(t1, 1.15f, 492);
	text_b(480 - twidth_b(1.15f, t1) / 2, 240, col_fg(), 1.15f, t1);
	if (l2) {
		char t2[160]; snprintf(t2, sizeof t2, "%s", l2);
		trunc_fit(t2, 0.90f, 492);
		text(480 - twidth(0.90f, t2) / 2, 286, col_dim(), 0.90f, t2);
	}
	end_frame();
}

static void gh_cache_path(const char *full, char *out, int outsz)
{
	char safe[96]; int o = 0;
	for (const char *p = full; *p && o < 90; p++) safe[o++] = (isalnum((unsigned char)*p) || *p == '-' || *p == '_') ? *p : '_';
	safe[o] = 0;
	snprintf(out, outsz, GH_CACHE_DIR "/%s.txt", safe);
}

static int gh_ensure_tree_cache(const char *full, char *branchInOut, int bsz, int forceRefresh)
{
	sceIoMkdir("ux0:data", 0777);
	sceIoMkdir(DATA_DIR, 0777);
	sceIoMkdir(GH_CACHE_DIR, 0777);
	char cpath[200];
	gh_cache_path(full, cpath, sizeof cpath);
	if (!forceRefresh) {
		FILE *chk = fopen(cpath, "r");
		if (chk) {
			char first[64] = "";
			if (fgets(first, sizeof first, chk) && !strncmp(first, "#BRANCH ", 8)) {
				first[strcspn(first, "\r\n")] = 0;
				if (branchInOut && bsz > 1 && first[8]) snprintf(branchInOut, bsz, "%s", first + 8);
			}
			fclose(chk);
			return 1;
		}
	}
	char branch[32];
	snprintf(branch, sizeof branch, "%s", (branchInOut && branchInOut[0]) ? branchInOut : "master");
	char url[320], *data = NULL; size_t len = 0;
	snprintf(url, sizeof url, "https://api.github.com/repos/%s/git/trees/%s?recursive=1", full, branch);
	int rc = fetch(url, &data, &len, NULL, 1);
	if (rc == -404 && !strcmp(branch, "master")) {
		snprintf(branch, sizeof branch, "main");
		snprintf(url, sizeof url, "https://api.github.com/repos/%s/git/trees/%s?recursive=1", full, branch);
		rc = fetch(url, &data, &len, NULL, 1);
	}
	if (rc != 0 || !data) { free(data); return rc ? rc : -1; }
	if (branchInOut && bsz > 1) snprintf(branchInOut, bsz, "%s", branch);

	FILE *out = fopen(cpath, "w");
	if (!out) { free(data); return -1; }
	fprintf(out, "#BRANCH %s\n", branch);
	const char *end = data + len;
	const char *tree = strstr(data, "\"tree\"");
	if (tree) {
		const char *arr = strchr(tree, '[');
		if (arr) {
			const char *p = arr + 1;
			while (p < end) {
				while (p < end && *p != '{' && *p != ']') p++;
				if (p >= end || *p == ']') break;
				const char *oe = json_obj_end(p, end);
				char path[360] = "", type[16] = "";
				int sz = 0;
				const char *v;
				if ((v = json_find_key_in_obj(p, oe, "path")) && *v == '"') json_read_str(v, path, sizeof path);
				if ((v = json_find_key_in_obj(p, oe, "type")) && *v == '"') json_read_str(v, type, sizeof type);
				if ((v = json_find_key_in_obj(p, oe, "size"))) sz = atoi(v);
				int pl = (int)strlen(path);

				if (!strcmp(type, "blob") && pl > 4 && !strcasecmp(path + pl - 4, ".xml") && (sz == 0 || sz >= 100 * 1024)) {
					int kb = sz > 0 ? (sz + 1023) / 1024 : 4500;
					fprintf(out, "%s|%d\n", path, kb);
				}
				p = oe;
			}
		}
	}
	fclose(out);
	free(data);
	return 1;
}

static int gh_match_cached_tree(const char *full, const char *needle_lc, char *preview, int psz)
{
	if (preview && psz > 0) preview[0] = 0;
	char cpath[200];
	gh_cache_path(full, cpath, sizeof cpath);
	FILE *f = fopen(cpath, "r");
	if (!f) return 0;
	char line[260];
	int cnt = 0, po = 0;
	if (preview && psz > 12) po = snprintf(preview, psz, "Matches: ");
	while (fgets(line, sizeof line, f)) {
		if (line[0] == '#') continue;
		char *bar = strchr(line, '|');
		if (bar) *bar = 0;
		line[strcspn(line, "\r\n")] = 0;
		const char *bn = strrchr(line, '/');
		bn = bn ? bn + 1 : line;
		if (!needle_lc || !needle_lc[0] || ci_find(bn, needle_lc)) {
			cnt++;
			if (preview && po < psz - 6) {
				if (cnt > 1) po += snprintf(preview + po, psz - po, ", ");
				if (po < psz - 4) po += snprintf(preview + po, psz - po, "%s", bn);
			}
		}
	}
	fclose(f);
	if (cnt == 0 && preview && psz > 0) preview[0] = 0;
	return cnt;
}

static int gh_fetch_repo_list(const char *url, GhRepo *out, int maxOut)
{
	char *data = NULL; size_t len = 0;
	int rc = fetch(url, &data, &len, NULL, 1);
	if (rc != 0 || !data) { free(data); return rc < 0 ? rc : -1; }
	int cnt = 0;
	const char *end = data + len;
	const char *items = strstr(data, "\"items\"");
	if (items) {
		const char *arr = strchr(items, '[');
		if (arr) {
			const char *p = arr + 1;
			while (p < end && cnt < maxOut) {
				while (p < end && *p != '{' && *p != ']') p++;
				if (p >= end || *p == ']') break;
				const char *oe = json_obj_end(p, end);
				GhRepo *r = &out[cnt];
				memset(r, 0, sizeof *r);
				const char *v;
				if ((v = json_find_key_in_obj(p, oe, "full_name")) && *v == '"') json_read_str(v, r->full, sizeof r->full);
				if ((v = json_find_key_in_obj(p, oe, "default_branch")) && *v == '"') json_read_str(v, r->branch, sizeof r->branch);
				if ((v = json_find_key_in_obj(p, oe, "description")) && *v == '"') json_read_str(v, r->desc, sizeof r->desc);
				if ((v = json_find_key_in_obj(p, oe, "stargazers_count"))) r->stars = atoi(v);
				if ((v = json_find_key_in_obj(p, oe, "forks_count"))) r->forks = atoi(v);
				if (!r->branch[0]) snprintf(r->branch, sizeof r->branch, "master");
				if (r->full[0]) cnt++;
				p = oe;
			}
		}
	}
	free(data);
	return cnt;
}

static void gh_load_base(int forceRefresh)
{
	if (!wifi_ok()) {
		snprintf(g_discStatus, sizeof g_discStatus, "No Wi-Fi connection. Connect in Vita Settings.");
		g_nbaseRepos = 0; g_nrepos = 0;
		return;
	}
	if (!forceRefresh && g_nbaseRepos > 0) return;
	draw_loading_modal("Scanning GitHub...", "bible xml repositories");
	int n = gh_fetch_repo_list("https://api.github.com/search/repositories?q=bible+xml&sort=stars&per_page=15", g_baseRepos, 15);
	if (n < 0) {
		g_nbaseRepos = 0;
		snprintf(g_discStatus, sizeof g_discStatus, n == -403 ? "GitHub rate limit reached. Try again later." : "Scan failed (err %d). Press Square to retry.", n);
		return;
	}
	g_nbaseRepos = n;

	int topN = g_nbaseRepos < 6 ? g_nbaseRepos : 6;
	for (int i = 0; i < topN; i++) {
		char cpath[200]; gh_cache_path(g_baseRepos[i].full, cpath, sizeof cpath);
		FILE *chk = fopen(cpath, "r");
		if (chk) { fclose(chk); if (!forceRefresh) continue; }
		draw_loading_modal("Indexing XML sources...", g_baseRepos[i].full);
		int rc = gh_ensure_tree_cache(g_baseRepos[i].full, g_baseRepos[i].branch, sizeof g_baseRepos[i].branch, forceRefresh);
		if (rc == -403) break;
	}
}

static int gh_has_repo_in(const GhRepo *arr, int cnt, const char *full)
{
	for (int i = 0; i < cnt; i++) if (!strcasecmp(arr[i].full, full)) return 1;
	return 0;
}

static void gh_apply_search(const char *query, int forceRefresh)
{
	gh_load_base(forceRefresh);
	g_nrepos = 0;
	if (!query || !query[0]) {
		for (int i = 0; i < g_nbaseRepos && g_nrepos < 28; i++) {
			g_repos[g_nrepos] = g_baseRepos[i];
			g_repos[g_nrepos].matchCnt = 0;
			g_repos[g_nrepos].matchPreview[0] = 0;
			g_nrepos++;
		}
		gh_sort_repos();
		if (g_nrepos > 0) g_discStatus[0] = 0;
		return;
	}
	char lq[64]; snprintf(lq, sizeof lq, "%s", query); lower_str(lq);

	for (int i = 0; i < g_nbaseRepos && g_nrepos < 28; i++) {
		char prev[140] = "";
		int mc = gh_match_cached_tree(g_baseRepos[i].full, lq, prev, sizeof prev);
		if (mc > 0) {
			g_repos[g_nrepos] = g_baseRepos[i];
			g_repos[g_nrepos].matchCnt = mc;
			g_repos[g_nrepos].rel = 2;
			snprintf(g_repos[g_nrepos].matchPreview, sizeof g_repos[g_nrepos].matchPreview, "%s", prev);
			g_nrepos++;
		}
	}

	if (wifi_ok()) {
		char qenc[160], url[320];
		url_encode_query(query, qenc, sizeof qenc);
		draw_loading_modal("Searching GitHub...", query);
		GhRepo extra[12];
		snprintf(url, sizeof url, "https://api.github.com/search/repositories?q=bible+xml+%s&sort=stars&per_page=10", qenc);
		int ne = gh_fetch_repo_list(url, extra, 10);
		if (ne == 0) {
			snprintf(url, sizeof url, "https://api.github.com/search/repositories?q=bible+%s&sort=stars&per_page=10", qenc);
			ne = gh_fetch_repo_list(url, extra, 10);
		}
		if (ne > 0) {
			for (int i = 0; i < ne && g_nrepos < 28; i++) {
				if (!gh_has_repo_in(g_repos, g_nrepos, extra[i].full)) {
					g_repos[g_nrepos] = extra[i];
					g_repos[g_nrepos].rel = 1;
					g_repos[g_nrepos].matchCnt = 0;
					g_repos[g_nrepos].matchPreview[0] = 0;
					g_nrepos++;
				}
			}
		}
	}

	for (int i = 0; i < g_nbaseRepos && g_nrepos < 28; i++) {
		if (!gh_has_repo_in(g_repos, g_nrepos, g_baseRepos[i].full)) {
			g_repos[g_nrepos] = g_baseRepos[i];
			g_repos[g_nrepos].matchCnt = 0;
			g_repos[g_nrepos].matchPreview[0] = 0;
			g_nrepos++;
		}
	}
	gh_sort_repos();
	if (g_nrepos == 0) snprintf(g_discStatus, sizeof g_discStatus, "No repositories found for \"%s\".", query);
	else g_discStatus[0] = 0;
}

static void parse_xml_lang_ver(const char *repoFull, const char *path, char *outLang, int lsz, char *outVer, int vsz)
{
	const char *bn = strrchr(path, '/');
	bn = bn ? bn + 1 : path;
	char stem[96];
	snprintf(stem, sizeof stem, "%s", bn);
	int sl = (int)strlen(stem);
	if (sl > 4 && !strcasecmp(stem + sl - 4, ".xml")) { stem[sl - 4] = 0; sl -= 4; }
	if (sl > 5 && !strcasecmp(stem + sl - 5, ".usfx")) { stem[sl - 5] = 0; sl -= 5; }
	else if (sl > 5 && !strcasecmp(stem + sl - 5, ".osis")) { stem[sl - 5] = 0; sl -= 5; }
	else if (sl > 8 && !strcasecmp(stem + sl - 8, ".zefania")) { stem[sl - 8] = 0; sl -= 8; }
	if (sl > 5 && !strcmp(stem + sl - 5, "Bible")) { stem[sl - 5] = 0; sl -= 5; }

	if (!strcasecmp(stem, "bible") || !strcasecmp(stem, "bibles")) {
		const char *e = bn - 1, *b = e;
		if (bn > path && e >= path) {
			while (b > path && b[-1] != '/') b--;
			if (e > b) {
				int cp = (int)(e - b) < lsz - 1 ? (int)(e - b) : lsz - 1;
				memcpy(outLang, b, cp); outLang[cp] = 0;
				snprintf(outVer, vsz, "Bible");
				return;
			}
		}
	}
	if (isupper((unsigned char)stem[0]) && !strchr(stem, '-') && !strchr(stem, '_') && !strchr(stem, ' ')) {
		int split = 1;
		while (stem[split] && islower((unsigned char)stem[split])) split++;
		if (split > 2 && stem[split]) {
			int cp = split < lsz - 1 ? split : lsz - 1;
			memcpy(outLang, stem, cp); outLang[cp] = 0;
			snprintf(outVer, vsz, "%s", stem + split);
			return;
		}
	}
	const char *sep = strpbrk(stem, "-_");
	if (sep && sep > stem && sep[1]) {
		static const char *iso[][2] = {
			{"eng","English"},{"spa","Spanish"},{"por","Portuguese"},{"fra","French"},{"fre","French"},
			{"deu","German"},{"ger","German"},{"ita","Italian"},{"dut","Dutch"},{"nld","Dutch"},
			{"rus","Russian"},{"ron","Romanian"},{"pol","Polish"},{"cze","Czech"},{"dan","Danish"},
			{"fin","Finnish"},{"hun","Hungarian"},{"nor","Norwegian"},{"swe","Swedish"},{"swa","Swahili"},
			{"vie","Vietnamese"},{"chi","Chinese"},{"zho","Chinese"},{"kor","Korean"},{"jpn","Japanese"},
			{"tgl","Tagalog"},{"ceb","Cebuano"},{"lat","Latin"},{"heb","Hebrew"},{"grc","Greek"},
			{"ind","Indonesian"},{"msa","Malay"},{"tur","Turkish"},{"ukr","Ukrainian"},{"bul","Bulgarian"}
		};
		int plen = (int)(sep - stem);
		const char *mapped = NULL;
		for (unsigned i = 0; i < sizeof iso / sizeof iso[0]; i++) {
			if (plen == (int)strlen(iso[i][0]) && !strncasecmp(stem, iso[i][0], plen)) { mapped = iso[i][1]; break; }
		}
		if (mapped) {
			snprintf(outLang, lsz, "%s", mapped);
			snprintf(outVer, vsz, "%s", sep + 1);
			return;
		}
	}
	const char *rname = strchr(repoFull, '/');
	snprintf(outLang, lsz, "%s", rname ? rname + 1 : repoFull);
	snprintf(outVer, vsz, "%s", stem[0] ? stem : bn);
}

static void gh_inspect_and_add_repo(const char *full, const char *branchIn)
{
	if (!wifi_ok()) { message_box("No Wi-Fi connection.", "Connect to Wi-Fi in Settings, then try again.", 0); return; }
	if (gh_is_repo_added(full)) {
		char l1[120];
		snprintf(l1, sizeof l1, "Remove %s from your sources?", full);
		if (message_box(l1, "Already installed Bibles will stay on your Vita.", 1)) {
			gh_remove_repo(full);
			message_box("Source removed.", full, 0);
		}
		return;
	}
	char branch[32];
	snprintf(branch, sizeof branch, "%s", (branchIn && branchIn[0]) ? branchIn : "master");
	draw_loading_modal("Scanning repository XML files...", full);
	int rc = gh_ensure_tree_cache(full, branch, sizeof branch, 0);
	if (rc <= 0) {
		char l2[100];
		snprintf(l2, sizeof l2, rc == -403 ? "GitHub API rate limit reached." : "Error %d (check repo name or Wi-Fi).", rc);
		message_box("Could not scan repository.", l2, 0);
		return;
	}
	int totalXml = gh_match_cached_tree(full, NULL, NULL, 0);
	if (totalXml == 0) {
		message_box("No Bible XML files found.", full, 0);
		return;
	}
	char lq[64] = "";
	int matchOnly = 0, matchXml = 0;
	if (g_discQuery[0] && !strchr(g_discQuery, '/')) {
		snprintf(lq, sizeof lq, "%s", g_discQuery); lower_str(lq);
		matchXml = gh_match_cached_tree(full, lq, NULL, 0);
	}
	if (matchXml > 0 && matchXml < totalXml) {
		char l1[140], o1[64], o2[64];
		snprintf(l1, sizeof l1, "%s (%d XML files)", full, totalXml);
		snprintf(o1, sizeof o1, "{X} Add matching (%d)", matchXml);
		snprintf(o2, sizeof o2, "{S} Add all (%d)", totalXml);
		int ch = choice_box(l1, "Choose what to add to your Download Bibles list:", o1, o2, "{O} Cancel");
		if (ch == 0) return;
		matchOnly = (ch == 1);
	} else {
		char l1[140];
		snprintf(l1, sizeof l1, "Found %d XML file%s in %s", totalXml, totalXml == 1 ? "" : "s", full);
		if (!message_box(l1, "Add this repository to your Download Bibles list?", 1)) return;
	}

	char cpath[200]; gh_cache_path(full, cpath, sizeof cpath);
	FILE *in = fopen(cpath, "r");
	FILE *out = fopen(CUSTOM_SOURCES_FILE, "a");
	if (!in || !out) { if (in) fclose(in); if (out) fclose(out); message_box("Could not save source.", NULL, 0); return; }
	fprintf(out, "#REPO %s\n", full);
	char line[400];
	int added = 0;
	while (fgets(line, sizeof line, in) && added < 1500) {
		if (line[0] == '#') continue;
		line[strcspn(line, "\r\n")] = 0;
		char *bar = strchr(line, '|');
		int kb = 4500;
		if (bar) { *bar++ = 0; kb = atoi(bar); if (kb <= 0) kb = 4500; }
		const char *bn = strrchr(line, '/'); bn = bn ? bn + 1 : line;
		if (matchOnly && !ci_find(bn, lq)) continue;
		char lang[40], ver[56], rawUrl[420], encPath[330];
		parse_xml_lang_ver(full, line, lang, sizeof lang, ver, sizeof ver);
		url_encode_path(line, encPath, sizeof encPath);
		snprintf(rawUrl, sizeof rawUrl, "https://raw.githubusercontent.com/%s/%s/%s", full, branch, encPath);
		fprintf(out, "%s|%s|%s|%d|0\n", rawUrl, lang, ver, kb);
		added++;
	}
	fclose(in); fclose(out);
	load_sources();
	build_langs();
	char l1[120];
	snprintf(l1, sizeof l1, "Added %d XML source%s!", added, added == 1 ? "" : "s");
	message_box(l1, "Open Download Bibles to browse and download.", 0);
}

// ---- Local Importer
typedef struct {
	char path[240], name[96], lang[40], ver[56], fmt[20];
	int kb, sel, already;
} LocalCandidate;
static LocalCandidate g_local[64];
static int g_nlocal = 0;

static int sniff_txt_bible(const char *path, char *outLang, int lsz, char *outVer, int vsz)
{
	FILE *f = fopen(path, "r");
	if (!f) return 0;
	char line[512];
	int validVerses = 0, hasHeader = 0, linesRead = 0;
	while (linesRead < 80 && fgets(line, sizeof line, f)) {
		linesRead++;
		line[strcspn(line, "\r\n")] = 0;
		if (!line[0]) continue;
		if (linesRead == 1 && line[0] == '#') {
			char tmp[200]; snprintf(tmp, sizeof tmp, "%s", line + 1);
			char *t1 = strchr(tmp, '\t');
			if (t1) {
				*t1++ = 0;
				char *t2 = strchr(t1, '\t');
				if (t2) *t2 = 0;
				if (tmp[0] && t1[0]) {
					snprintf(outLang, lsz, "%s", tmp);
					snprintf(outVer, vsz, "%s", t1);
					hasHeader = 1;
				}
			}
			continue;
		}
		int bk = 0, ch = 0, vs = 0, off = 0;
		if (sscanf(line, "%d %d %d %n", &bk, &ch, &vs, &off) >= 3 &&
			bk >= 1 && bk <= 73 && ch >= 1 && ch <= 151 && vs >= 1 && off > 0 && line[off]) {
			validVerses++;
		}
	}
	fclose(f);
	return (validVerses >= 5 || (hasHeader && validVerses >= 1));
}

static int sniff_bible_file(const char *path, const char *fname, char *outLang, int lsz, char *outVer, int vsz, char *outFmt, int fsz, int *outKb)
{
	int nl = (int)strlen(fname);
	int isXml = (nl > 4 && !strcasecmp(fname + nl - 4, ".xml"));
	int isTxt = (nl > 4 && !strcasecmp(fname + nl - 4, ".txt"));
	if (!isXml && !isTxt) return 0;

	FILE *f = fopen(path, "rb");
	if (!f) return 0;
	fseek(f, 0, SEEK_END);
	long sz = ftell(f);
	fseek(f, 0, SEEK_SET);
	if (sz < 512) { fclose(f); return 0; }
	if (outKb) *outKb = (int)((sz + 1023) / 1024);

	char head[2049];
	size_t rd = fread(head, 1, sizeof(head) - 1, f);
	fclose(f);
	head[rd] = 0;

	parse_xml_lang_ver("Local/Import", fname, outLang, lsz, outVer, vsz);
	if (!strcmp(outLang, "Import")) snprintf(outLang, lsz, "Local");

	if (isXml) {
		if (is_usfx(head, rd)) { snprintf(outFmt, fsz, "USFX XML"); return 1; }
		if (is_osis(head, rd)) { snprintf(outFmt, fsz, "OSIS XML"); return 1; }
		if (is_zefania(head, rd)) { snprintf(outFmt, fsz, "Zefania XML"); return 1; }
		if (strstr(head, "<XMLBIBLE") || strstr(head, "<xmlbible") ||
			(strstr(head, "<book") && (strstr(head, "<chapter") || strstr(head, "<verse")))) {
			snprintf(outFmt, fsz, "Bible XML");
			return 1;
		}
		return 0;
	}
	if (isTxt) {
		if (sniff_txt_bible(path, outLang, lsz, outVer, vsz)) {
			snprintf(outFmt, fsz, "Bible TXT");
			return 1;
		}
	}
	return 0;
}

static void scan_local_folder(const char *dir, int skipInstalledTxt)
{
	SceUID d = sceIoDopen(dir);
	if (d < 0) return;
	SceIoDirent e;
	memset(&e, 0, sizeof e);
	while (sceIoDread(d, &e) > 0 && g_nlocal < 64) {
		const char *nm = e.d_name;
		if (nm[0] == '.') { memset(&e, 0, sizeof e); continue; }
		if (!strcmp(nm, "state.txt") || !strcmp(nm, "marks.txt") || !strcmp(nm, "notes.txt") ||
			!strcmp(nm, "source.txt") || !strcmp(nm, "custom_sources.txt") || !strcmp(nm, "clipboard.txt") ||
			!strcmp(nm, "guide_notes.txt")) {
			memset(&e, 0, sizeof e); continue;
		}
		int nl = (int)strlen(nm);
		if (skipInstalledTxt && nl > 4 && !strcasecmp(nm + nl - 4, ".txt")) {
			memset(&e, 0, sizeof e); continue;
		}
		char full[240];
		snprintf(full, sizeof full, "%s/%s", dir, nm);
		char lang[40], ver[56], fmt[20];
		int kb = 0;
		if (sniff_bible_file(full, nm, lang, sizeof lang, ver, sizeof ver, fmt, sizeof fmt, &kb)) {

			int dup = 0;
			for (int i = 0; i < g_nlocal; i++) if (!strcasecmp(g_local[i].name, nm)) { dup = 1; break; }
			if (!dup) {
				LocalCandidate *lc = &g_local[g_nlocal++];
				memset(lc, 0, sizeof *lc);
				snprintf(lc->path, sizeof lc->path, "%s", full);
				snprintf(lc->name, sizeof lc->name, "%s", nm);
				snprintf(lc->lang, sizeof lc->lang, "%s", lang);
				snprintf(lc->ver, sizeof lc->ver, "%s", ver);
				snprintf(lc->fmt, sizeof lc->fmt, "%s", fmt);
				lc->kb = kb;
				char outBase[96]; snprintf(outBase, sizeof outBase, "%s", nm);
				if (nl > 4) strcpy(outBase + nl - 4, ".txt");
				lc->already = (find_installed(outBase) >= 0);
				lc->sel = !lc->already;
			}
		}
		memset(&e, 0, sizeof e);
	}
	sceIoDclose(d);
}

static void scan_local_candidates(void)
{
	sceIoMkdir("ux0:data", 0777);
	sceIoMkdir(DATA_DIR, 0777);
	sceIoMkdir(IMPORT_DIR, 0777);
	g_nlocal = 0;
	scan_local_folder(IMPORT_DIR, 0);
	scan_local_folder(DATA_DIR, 1);
}

static int count_local_sel(void)
{
	int n = 0;
	for (int i = 0; i < g_nlocal; i++) if (g_local[i].sel) n++;
	return n;
}

static void import_local_selected(void)
{
	int count = count_local_sel();
	if (!count) { message_box("Nothing selected.", "Press X on a Bible file to tick it first.", 0); return; }
	int done = 0;
	char lastBase[96] = "";
	set_clocks(1);
	for (int i = 0; i < g_nlocal; i++) {
		if (!g_local[i].sel) continue;
		LocalCandidate *lc = &g_local[i];
		char l2[140]; snprintf(l2, sizeof l2, "%s (%s)", lc->name, lc->fmt);
		draw_loading_modal("Importing Bible...", l2);

		char outBase[96], dstPath[220];
		snprintf(outBase, sizeof outBase, "%s", lc->name);
		int bl = (int)strlen(outBase);
		if (bl > 4) strcpy(outBase + bl - 4, ".txt");
		snprintf(dstPath, sizeof dstPath, DATA_DIR "/%s", outBase);

		FILE *in = fopen(lc->path, "rb");
		if (!in) continue;
		fseek(in, 0, SEEK_END);
		long sz = ftell(in);
		fseek(in, 0, SEEK_SET);
		if (sz <= 0) { fclose(in); continue; }
		char *data = malloc((size_t)sz + 1);
		if (!data || fread(data, 1, (size_t)sz, in) != (size_t)sz) { free(data); fclose(in); continue; }
		fclose(in);
		data[sz] = 0;
		{ size_t dl = (size_t)sz; data = bible_to_utf8(data, &dl); sz = (long)dl; }

		int verses = 0;
		if (!strcmp(lc->fmt, "Bible TXT")) {

			char *p = data;
			int hasHdr = (*p == '#');
			while (*p) {
				char *e = strchr(p, '\n');
				if (e) *e = 0;
				int bk = 0, ch = 0, vs = 0, off = 0;
				if (*p != '#' && sscanf(p, "%d %d %d %n", &bk, &ch, &vs, &off) >= 3 &&
					bk >= 1 && bk <= 73 && ch >= 1 && ch <= 151 && vs >= 1 && off > 0 && p[off]) {
					verses++;
				}
				if (!e) break;
				p = e + 1;
			}
			if (verses >= 1000) {
				FILE *fin2 = fopen(lc->path, "rb");
				FILE *fout = fopen(dstPath, "wb");
				if (fin2 && fout) {
					if (!hasHdr) fprintf(fout, "#%s\t%s\tLocal\n", lc->lang, lc->ver);
					char buf[8192]; size_t r;
					while ((r = fread(buf, 1, sizeof buf, fin2)) > 0) fwrite(buf, 1, r, fout);
				}
				if (fin2) fclose(fin2);
				if (fout) fclose(fout);
			}
		} else {
			FILE *out = fopen(dstPath, "w");
			if (out) {
				if (is_usfx(data, (size_t)sz)) verses = convert_usfx(data, (size_t)sz, out, lc->lang, lc->ver);
				else if (is_osis(data, (size_t)sz)) verses = convert_osis(data, (size_t)sz, out, lc->lang, lc->ver);
				else if (is_zefania(data, (size_t)sz)) verses = convert_zefania(data, (size_t)sz, out, lc->lang, lc->ver);
				else verses = convert_xml(data, (size_t)sz, out, lc->lang, lc->ver);
				fclose(out);
			}
		}
		free(data);

		if (verses < 1000) {
			sceIoRemove(dstPath);
			char l1[140]; snprintf(l1, sizeof l1, "Skipped: %s", lc->name);
			message_box(l1, "File is not a complete Bible (needs 1,000+ verses).", 0);
			continue;
		}
		snprintf(lastBase, sizeof lastBase, "%s", outBase);
		lc->sel = 0;
		lc->already = 1;
		done++;
	}
	set_clocks(0);
	scan_installed();
	if (g_ninst > 0) {
		int idxPrim = lastBase[0] ? find_installed(lastBase) : -1;
		if (g_prim < 0 || idxPrim >= 0) {
			if (idxPrim < 0 || !set_primary(idxPrim)) {
				for (int k = 0; k < g_ninst; k++) if (set_primary(k)) break;
			}
			if (g_prim >= 0) wrap_chapter();
		}
	}
	if (done > 0) save_all();
	char l1[120];
	snprintf(l1, sizeof l1, "Imported %d Bible%s.", done, done == 1 ? "" : "s");
	if (done > 0) {
		g_setupHasBack = 1;
		int ch = choice_box(l1, "Ready for offline reading. Continue to the app?", "{X} Continue to App", "{S} Stay Here", NULL);
		if (ch == 1) go_home();
	} else {
		message_box(l1, "No Bible was imported.", 0);
	}
}

static void draw_local_screen(void)
{
	bars("Local Bible Files", NULL, NULL);
	rrect_outline(20, 50, SCR_W - 40, 432, 18, col_border(), col_card());

	int y0 = 62, y1 = 446, rowh = 56, vis = (y1 - y0) / rowh;
	if (g_top < 0) g_top = 0;
	int hasSb = (g_nlocal > vis);
	int rowW = hasSb ? (SCR_W - 86) : (SCR_W - 68);

	for (int i = 0; i < vis && g_top + i < g_nlocal; i++) {
		int idx = g_top + i, y = y0 + i * rowh;
		LocalCandidate *lc = &g_local[idx];
		if (idx == g_sel) rrect(34, y + 4, rowW, rowh - 8, (rowh - 8) / 2, col_sel());
		draw_checkbox(54, y + (rowh - 22) / 2, 22, lc->sel);

		int badgeW = 0;
		if (lc->already) badgeW = twidth(0.80f, "(installed)") + 22;
		char line[160];
		snprintf(line, sizeof line, "%s %s  (%s, %d.%d MB)", lc->lang, lc->ver, lc->fmt, lc->kb / 1024, (lc->kb % 1024) / 103);
		trunc_fit_b(line, 1.00f, rowW - 110 - badgeW);
		text_b(90, text_y_center(y + 4, rowh - 8, 1.00f), col_fg(), 1.00f, line);

		if (lc->already) {
			unsigned int bBg = idx == g_sel ? (g_night ? RGBA8(0x36, 0x52, 0x4A, 255) : RGBA8(0xBD, 0xD2, 0xC6, 255)) : col_sel();
			pill_w(34 + rowW - 14 - badgeW, y + (rowh - 26) / 2, badgeW, 26, "(installed)", 0.80f, 0, bBg, col_acc());
		}
	}
	if (hasSb) {
		int trackH = y1 - y0 - 16, barH = (trackH * vis) / g_nlocal;
		if (barH < 24) barH = 24;
		int maxTop = g_nlocal - vis, barY = y0 + 8 + (maxTop > 0 ? ((trackH - barH) * g_top) / maxTop : 0);
		rrect(SCR_W - 36, y0 + 8, 6, trackH, 3, col_surf());
		rrect(SCR_W - 36, barY, 6, barH, 3, col_dim());
	}
	if (g_nlocal == 0) {
		draw_wrapped_text(50, 128, SCR_W - 100, 26, 2, col_fg(), 1.02f, 1, "No local Bible files found.");
		draw_wrapped_text(50, 164, SCR_W - 100, 24, 2, col_dim(), 0.90f, 0, "Copy Bible XML (USFX, OSIS, Zefania, XML) or converted Bible .txt files into:");
		draw_wrapped_text(50, 214, SCR_W - 100, 24, 1, col_acc(), 0.94f, 1, "ux0:data/VitaBible/import/");
		draw_wrapped_text(50, 248, SCR_W - 100, 24, 2, col_dim(), 0.86f, 0, "Non-Bible files (ebooks, PDFs, plain text) are automatically ignored.");
	} else {
		char st[140]; snprintf(st, sizeof st, "Folder: ux0:data/VitaBible/import/  (only verified Bible formats are listed)");
		trunc_fit(st, 0.74f, SCR_W - 96);
		text(48, 472, col_dim(), 0.74f, st);
	}

	int cs = count_local_sel();
	char rb[64];
	if (cs > 0) snprintf(rb, sizeof rb, "{M} Import selected (%d)", cs);
	draw_bot_bar((SETUP_BACK() || g_prevScreen == S_LIST || g_prevScreen == S_LANG) ? "{O} Back" : "{O} Home", "{S} Rescan    {X} Select", cs > 0 ? rb : NULL, 1);
}

static void draw_setup_screen(void)
{
	text_b(24, text_y_center(10, 36, 1.38f), col_fg(), 1.38f, tr(T_APP_TITLE));
	rrect_outline(110, 82, 740, 372, 24, col_border(), col_card());

	char wt[96]; snprintf(wt, sizeof wt, "Welcome to Vita Bible Reader");
	trunc_fit_b(wt, 1.30f, 680);
	text_b(480 - twidth_b(1.30f, wt) / 2, 132, col_fg(), 1.30f, wt);
	char ws[120]; snprintf(ws, sizeof ws, "No Bible is installed yet. Choose where to load your Bibles from:");
	trunc_fit(ws, 0.90f, 680);
	text(480 - twidth(0.90f, ws) / 2, 168, col_dim(), 0.90f, ws);

	const char *titles[2] = {"Local Files (ux0:data/VitaBible/import/)", "GitHub Sources & Public-Domain Catalog"};
	const char *subs[2] = {
		"Scan local storage for Bible XML, USFX, OSIS, Zefania, or Bible .txt files",
		"Download from the built-in public-domain catalog or search GitHub repos"
	};
	const int icons[2] = {UI_IC_LIST, UI_IC_DOWNLOAD};
	for (int i = 0; i < 2; i++) {
		int y = 206 + i * 106;
		int foc = (g_setupSel == i);
		rrect_shadow(150, y, 660, 88, 20);
		if (foc) rrect_border2(150, y, 660, 88, 20, col_acc(), col_pri());
		else rrect_outline(150, y, 660, 88, 20, col_border(), col_surf());
		rrect(172, y + 24, 40, 40, 20, foc ? col_acc() : col_pill());
		draw_ui_icon(icons[i], 192, y + 44, 20.0f, foc ? col_on_acc() : col_fg());
		char tb[96], sb[140];
		snprintf(tb, sizeof tb, "%s", titles[i]);
		snprintf(sb, sizeof sb, "%s", subs[i]);
		trunc_fit_b(tb, 1.04f, 560);
		trunc_fit(sb, 0.82f, 560);
		text_b(228, y + 36, foc ? col_on_pri() : col_fg(), 1.04f, tb);
		text(228, y + 64, foc ? col_on_pri_sub() : col_dim(), 0.82f, sb);
	}

	const char *dm = g_night ? "{E} Light Mode" : "{E} Dark Mode";
	const char *leftBtn = g_setupHasBack ? "{M} Continue to App" : (g_setupFromHome ? "{O} Back" : "{O} Skip");
	vita2d_draw_rectangle(0, 492, SCR_W, 1, col_border());
	if (g_setupHasBack) pill_h(18, 501, 34, leftBtn, 0.86f, 0, col_acc(), col_on_acc());
	else pill_h(18, 501, 34, leftBtn, 0.86f, 0, col_surf(), col_fg());
	const char *ctr = "{D} Navigate    {X} Choose";
	draw_hint(480 - hint_width(0.8f, ctr) / 2, text_y_center(501, 34, 0.8f), col_dim(), 0.8f, ctr);
	int dw = hint_width(0.86f, dm) + 24;
	pill_w(SCR_W - 18 - dw, 501, dw, 34, dm, 0.86f, 0, col_surf(), col_fg());
}

static void draw_discover_screen(void)
{
	static int addFc = 0;
	if (addFc-- <= 0) { gh_refresh_added(); addFc = 20; }
	bars("Discover Sources", NULL, NULL);

	rrect_shadow(20, 48, SCR_W - 40, 40, 20);
	rrect_outline(20, 48, SCR_W - 40, 40, 20, col_border(), col_surf());
	draw_ps_btn_col(42, 68, 9, 'T', col_acc());
	draw_ui_icon(UI_IC_SEARCH, 66, 68, 16.0f, col_dim());
	const char *qShown = g_discQuery[0] ? g_discQuery : "Search language, version, or owner/repo...";
	int hasQ = (g_discQuery[0] != 0);
	char qtmp[120]; snprintf(qtmp, sizeof qtmp, "%s", qShown);
	int qMaxW = (hasQ ? (SCR_W - 220) : (SCR_W - 134)) - 84;
	trunc_fit(qtmp, 0.90f, qMaxW);
	text(84, text_y_center(48, 40, 0.90f), hasQ ? col_fg() : col_dim(), 0.90f, qtmp);
	if (hasQ) pill_w(SCR_W - 208, 54, 78, 28, "Clear", 0.82f, col_border(), col_card(), col_fg());
	pill_w(SCR_W - 122, 54, 92, 28, "Search", 0.82f, 0, col_acc(), col_on_acc());

	rrect_outline(20, 94, SCR_W - 40, 54, 14, col_border(), col_surf());
	draw_wrapped_text(34, 109, SCR_W - 68, 15, 4, col_dim(), 0.68f, 0,
		"This app contains no bundled textual content or copyrighted works. Its default catalog indexes exclusively open-licensed and public-domain works, while all third-party GitHub repositories and local files are retrieved and utilized solely at the user's discretion. This app and its developer(s) expressly disclaim all responsibility and liability whatsoever for external sources, copyrighted materials, or their use.");

	rrect_outline(20, 154, SCR_W - 40, 328, 18, col_border(), col_card());
	int y0 = 162, y1 = 452, rowh = 58, vis = (y1 - y0) / rowh;
	if (g_top < 0) g_top = 0;
	int hasSb = (g_nrepos > vis);
	int rowW = hasSb ? (SCR_W - 86) : (SCR_W - 68);
	for (int i = 0; i < vis && g_top + i < g_nrepos; i++) {
		int idx = g_top + i, y = y0 + i * rowh;
		GhRepo *r = &g_repos[idx];
		if (idx == g_sel) rrect(34, y + 3, rowW, rowh - 6, 16, col_sel());
		int added = r->added;
		int bw = 88, bx = 34 + rowW - 12 - bw;
		pill_w(bx, y + (rowh - 30) / 2, bw, 30, added ? "Added" : "+ Add", 0.84f,
			added ? col_border() : 0, added ? col_surf() : col_acc(), added ? col_acc() : col_on_acc());
		char hdr[140];
		snprintf(hdr, sizeof hdr, "%s   (%d stars)", r->full, r->stars);
		int badgeW = 0;
		char mb[32] = "";
		if (r->matchCnt > 0) {
			snprintf(mb, sizeof mb, "%d match%s", r->matchCnt, r->matchCnt == 1 ? "" : "es");
			badgeW = twidth_b(0.74f, mb) + 20;
		}
		int hdrMaxW = bx - 68 - badgeW;
		if (hdrMaxW < 140) hdrMaxW = 140;
		trunc_fit_b(hdr, 0.98f, hdrMaxW);
		text_b(50, y + 23, col_fg(), 0.98f, hdr);
		if (r->matchCnt > 0) {
			int mx = 50 + twidth_b(0.98f, hdr) + 10;
			rrect(mx, y + 9, badgeW, 20, 10, col_pri());
			text_b(mx + 10, text_y_center(y + 9, 20, 0.74f), col_acc(), 0.74f, mb);
		}
		char dsc[160];
		if (r->matchCnt > 0 && r->matchPreview[0]) snprintf(dsc, sizeof dsc, "%s", r->matchPreview);
		else snprintf(dsc, sizeof dsc, "%s", r->desc[0] ? r->desc : "Public GitHub repository");
		trunc_fit(dsc, 0.80f, bx - 58);
		text(50, y + 44, r->matchCnt > 0 ? col_acc() : col_dim(), 0.80f, dsc);
	}
	if (hasSb) {
		int trackH = y1 - y0 - 12, barH = (trackH * vis) / g_nrepos;
		if (barH < 24) barH = 24;
		int maxTop = g_nrepos - vis, barY = y0 + 6 + (maxTop > 0 ? ((trackH - barH) * g_top) / maxTop : 0);
		rrect(SCR_W - 36, y0 + 6, 6, trackH, 3, col_surf());
		rrect(SCR_W - 36, barY, 6, barH, 3, col_dim());
	}
	if (g_nrepos == 0) {
		draw_wrapped_text(50, 200, SCR_W - 100, 26, 3, col_dim(), 0.94f, 0, g_discStatus[0] ? g_discStatus : "Press Square to scan GitHub or Triangle to search.");
	} else if (g_discStatus[0]) {
		char dst[160]; snprintf(dst, sizeof dst, "%s", g_discStatus);
		trunc_fit(dst, 0.72f, SCR_W - 96);
		text(48, 474, col_dim(), 0.72f, dst);
	}

	draw_bot_bar("{O} Back", "{T} Search    {S} Refresh    {X} Add Source", NULL, 0);
}

static int lang_sel(const char *lang) { if (!lang) return 0; int n = 0; for (int i = 0; i < g_nsrc; i++) if (g_src[i].sel && !strcmp(g_src[i].lang, lang)) n++; return n; }

static const char *row_lang(int i, char *b, int sz)
{
	if (i < 0 || i >= g_nlangs || !g_langs || !g_langs[i]) { if (sz > 0) b[0] = 0; return b; }
	if (i == 0) snprintf(b, sz, "Popular versions  (%d)", g_langCnt[0]);
	else {
		int s = lang_sel(g_langs[i]);
		if (s) snprintf(b, sz, "%s  (%d)   [%d selected]", g_langs[i], g_langCnt[i], s);
		else snprintf(b, sz, "%s  (%d)", g_langs[i], g_langCnt[i]);
	}
	return b;
}
static const char *row_book(int i, char *b, int sz) { snprintf(b, sz, "%s", book_name(i + 1)); return b; }
static const char *row_inst(int i, char *b, int sz)
{
	snprintf(b, sz, "%s %s", g_inst[i].lang, g_inst[i].ver);
	return b;
}
static int inst_active(int i) { return i == g_prim || i == g_cmp; }
static const char *inst_note(int i) { return i == g_prim ? "(active version 1)" : (i == g_cmp ? "(active version 2)" : NULL); }
static const char *row_row(int i, char *b, int sz) { snprintf(b, sz, "%s", g_rows[i].text); return b; }

static char g_homeItems[12][100];
static int g_nhome;

static void draw_ver_list(int n, int sel, int *top, int rowh, int y0, int y1)
{
	if (n > g_nv) n = g_nv;
	if (n < 0) n = 0;
	rrect_outline(20, 50, SCR_W - 40, 432, 18, col_border(), col_card());
	int visible = (y1 - y0) / rowh;
	int maxTop = n > visible ? n - visible : 0;
	if (*top > maxTop) *top = maxTop;
	if (*top < 0) *top = 0;
	int hasSb = (n > visible);
	int rowW = hasSb ? (SCR_W - 86) : (SCR_W - 68);
	for (int i = 0; i < visible && *top + i < n; i++) {
		int idx = *top + i, y = y0 + i * rowh;
		if (!g_vidx) break;
		int si = g_vidx[idx];
		if (si < 0 || si >= g_nsrc) continue;
		Source *s = &g_src[si];
		if (idx == sel) rrect(34, y + 4, rowW, rowh - 8, (rowh - 8) / 2, col_sel());
		draw_checkbox(54, y + (rowh - 22) / 2, 22, s->sel);
		char line[140];
		snprintf(line, sizeof line, "%s %s - %d.%d MB", s->lang, s->ver,
			s->kb / 1024, (s->kb % 1024) / 103);
		trunc_fit_b(line, 1.05f, rowW - 220);
		text_b(90, text_y_center(y + 4, rowh - 8, 1.05f), col_fg(), 1.05f, line);
		for (int k = 0; k < g_ninst; k++) {
			char base[96]; src_base(s, base, sizeof base);
			int bl = strlen(base); if (bl > 4) strcpy(base + bl - 4, ".txt");
			if (!strcmp(base, g_inst[k].file)) {
				int bw = twidth(0.82f, "(installed)") + 24;
				unsigned int badgeBg = idx == sel
					? (g_night ? RGBA8(0x36, 0x52, 0x4A, 255) : RGBA8(0xBD, 0xD2, 0xC6, 255))
					: col_sel();
				pill_w(34 + rowW - 14 - bw, y + (rowh - 26) / 2, bw, 26, "(installed)", 0.82f, 0, badgeBg, col_acc());
				break;
			}
		}
	}
	if (hasSb) {
		int trackH = y1 - y0 - 16, barH = (trackH * visible) / n;
		if (barH < 24) barH = 24;
		int maxTop = n - visible, barY = y0 + 8 + (maxTop > 0 ? ((trackH - barH) * (*top)) / maxTop : 0);
		rrect(SCR_W - 36, y0 + 8, 6, trackH, 3, col_surf());
		rrect(SCR_W - 36, barY, 6, barH, 3, col_dim());
	}
	if (n == 0) text(50, y0 + 36, col_dim(), 1.0f, "(no matching versions)");
}

static void draw_lang_screen(int n)
{
	bars("Import", g_filter[0] ? g_filter : NULL, NULL);

	rrect_outline(20, 50, SCR_W - 40, 432, 18, col_border(), col_card());

	int bx = 34, by = 60, bw = SCR_W - 68, bh = 54;
	rrect_shadow(bx, by, bw, bh, 16);
	rrect_border2(bx, by, bw, bh, 16, col_acc(), col_pri());
	rrect(bx + 12, by + 11, 32, 32, 16, col_acc());
	draw_ui_icon(UI_IC_SEARCH, bx + 28, by + 27, 17.0f, col_on_acc());

	const char *btnLbl = "{S} Add Sources";
	int pillW = hint_width(0.88f, btnLbl) + 28;
	int pillX = bx + bw - 12 - pillW;
	pill_w(pillX, by + 10, pillW, 34, btnLbl, 0.88f, 0, col_acc(), col_on_acc());

	int textMaxW = pillX - (bx + 56) - 12;
	char bt[96], bs[128];
	snprintf(bt, sizeof bt, "Add or Discover Bible Sources");
	snprintf(bs, sizeof bs, "Search GitHub XML repositories by version, language, or owner/repo");
	trunc_fit_b(bt, 1.02f, textMaxW);
	trunc_fit(bs, 0.78f, textMaxW);
	text_b(bx + 56, by + 23, col_on_pri(), 1.02f, bt);
	text(bx + 56, by + 44, col_on_pri_sub(), 0.78f, bs);

	vita2d_draw_rectangle(36, 122, SCR_W - 72, 1, col_border());

	int maxN = g_nlangs + LANG_OFF();
	if (n > maxN) n = maxN;
	if (n < 0) n = 0;
	int y0 = 128, y1 = 468, rowh = 44;
	int visible = (y1 - y0) / rowh;
	int maxTop = n > visible ? n - visible : 0;
	if (g_top > maxTop) g_top = maxTop;
	if (g_top < 0) g_top = 0;
	int hasSb = (n > visible);
	int rowW = hasSb ? (SCR_W - 84) : (SCR_W - 64);
	char buf[200];
	for (int i = 0; i < visible && g_top + i < n; i++) {
		int idx = g_top + i, y = y0 + i * rowh;
		if (idx == g_sel) {
			rrect(32, y + 3, rowW, rowh - 6, (rowh - 6) / 2, col_sel());
		}
		const char *t = idx < LANG_OFF() ? "Local files  (ux0:data/VitaBible/import/)" : row_lang(idx - LANG_OFF(), buf, sizeof buf);
		char tmp[200];
		snprintf(tmp, sizeof tmp, "%s", t);
		trunc_fit(tmp, 1.0f, rowW - 36);
		text(50, text_y_center(y + 3, rowh - 6, 1.0f), col_fg(), 1.0f, tmp);
	}
	if (hasSb) {
		int trackH = y1 - y0 - 16, barH = (trackH * visible) / n;
		if (barH < 24) barH = 24;
		int maxTop = n - visible, barY = y0 + 8 + (maxTop > 0 ? ((trackH - barH) * g_top) / maxTop : 0);
		rrect(SCR_W - 36, y0 + 8, 6, trackH, 3, col_surf());
		rrect(SCR_W - 36, barY, 6, barH, 3, col_dim());
	}
	if (n == 0) text(50, y0 + 36, col_dim(), 1.0f, "(nothing here)");

	int cs = count_sel();
	char rb[64];
	if (cs > 0) snprintf(rb, sizeof rb, "{M} Download selected (%d)", cs);
	draw_bot_bar(SETUP_BACK() ? "{O} Back" : "{O} Home", "{T} Search    {X} Open", cs > 0 ? rb : NULL, 1);
}

static void draw_bot_bar(const char *left, const char *center, const char *right, int rightAcc)
{
	vita2d_draw_rectangle(0, 492, SCR_W, 1, col_border());
	if (left) pill_h(18, 501, 34, left, 0.86f, 0, col_surf(), col_fg());
	if (center) draw_hint(480 - hint_width(0.8f, center) / 2, text_y_center(501, 34, 0.8f), col_dim(), 0.8f, center);
	if (right) {
		int rw = hint_width(0.86f, right) + 24;
		unsigned int bg = rightAcc > 0 ? col_acc() : col_surf();
		unsigned int fg = rightAcc > 0 ? col_on_acc() : (rightAcc < 0 ? col_dim() : col_fg());
		pill_w(SCR_W - 18 - rw, 501, rw, 34, right, 0.86f, 0, bg, fg);
	}
}

enum {
	HF_SEARCH = 0, HF_VER, HF_VOTD,
	HF_PLAN, HF_BOOKMARKS, HF_NOTES, HF_HIGHLIGHTS,
	HF_ACT0, HF_ACT1, HF_ACT2, HF_ACT3, HF_ACT4, HF_ACT5
};
static int g_homeFocus = HF_ACT0;
static int g_marksFilter = -1;

static int count_marks_kind(char kind)
{
	int n = 0;
	for (int i = 0; i < g_nmarks; i++) if (g_marks[i].kind == kind) n++;
	return n;
}

static void set_rows(int n);
static void sess_sync_active(void)
{
	if (g_activeSess >= 0 && g_activeSess < g_nsess) {
		long long t = now_local();
		g_sess[g_activeSess].b = g_book;
		g_sess[g_activeSess].c = g_chap;
		g_sess[g_activeSess].v = g_cur;
		g_sess[g_activeSess].read = t;
		g_lastRead = t;
	}
}
static void sess_save_current(void)
{
	long long t = now_local();
	int k = -1;
	for (int i = 0; i < g_nsess; i++) if (g_sess[i].b == g_book && g_sess[i].c == g_chap && g_sess[i].v == g_cur) k = i;
	if (k < 0) {
		if (g_nsess < MAX_SESS) k = g_nsess++;
		else { k = 0; for (int i = 1; i < g_nsess; i++) if (g_sess[i].read < g_sess[k].read) k = i; }
	}
	g_sess[k] = (Sess){g_book, g_chap, g_cur, t, t};
	save_all();
	toast("Reading session saved");
}
static void open_sessions(void)
{
	char tb[40], tb2[40];
	set_rows(g_nsess + count_marks_kind('B') + 1);
	Row *r = &g_rows[g_nrows++];
	r->b = g_book; r->c = g_chap; r->v = g_cur; r->v2 = g_cur; r->kind = -1;
	fmt_time(g_lastRead, tb, sizeof tb);
	snprintf(r->text, sizeof r->text, "[Last read] %s %d:%d - %s", book_name(g_book), g_chap, g_cur, tb);
	int used[MAX_SESS] = {0};
	for (int n = 0; n < g_nsess; n++) {
		int k = -1;
		for (int i = 0; i < g_nsess; i++) if (!used[i] && (k < 0 || g_sess[i].read > g_sess[k].read)) k = i;
		used[k] = 1;
		r = &g_rows[g_nrows++];
		r->b = g_sess[k].b; r->c = g_sess[k].c; r->v = g_sess[k].v; r->v2 = r->v; r->kind = k;
		fmt_time(g_sess[k].saved, tb, sizeof tb); fmt_time(g_sess[k].read, tb2, sizeof tb2);
		snprintf(r->text, sizeof r->text, "[Saved] %s %d:%d - saved %s - read %s", book_name(r->b), r->c, r->v, tb, tb2);
	}
	for (int i = g_nmarks - 1; i >= 0; i--) {
		if (g_marks[i].kind != 'B') continue;
		r = &g_rows[g_nrows++];
		r->b = g_marks[i].b; r->c = g_marks[i].c; r->v = g_marks[i].v; r->v2 = r->v;
		r->kind = -2 - i; r->ts = g_marks[i].ts;
		const Verse *vv = bible_verse(&g_bib[0], r->b, r->c, r->v);
		if (g_marks[i].ts > 0) {
			fmt_date(g_marks[i].ts, tb, sizeof tb);
			snprintf(r->text, sizeof r->text, "[Bookmark] %s %d:%d - %s  %s", book_name(r->b), r->c, r->v, tb, vv ? vv->t : "");
		} else {
			snprintf(r->text, sizeof r->text, "[Bookmark] %s %d:%d  %s", book_name(r->b), r->c, r->v, vv ? vv->t : "");
		}
	}
	snprintf(g_msg, sizeof g_msg, "%s", tr(T_CONTINUE));
	g_listKind = LK_SESS; g_sel = g_top = 0; g_screen = S_LIST;
}

static void build_home(void)
{
	g_nhome = 0;
	if (g_prim >= 0) snprintf(g_homeItems[g_nhome++], 100, "%s (%s %d)", tr(T_CONTINUE), book_name(g_book), g_chap);
	else snprintf(g_homeItems[g_nhome++], 100, "Setup / Import Bible");
	snprintf(g_homeItems[g_nhome++], 100, "%s", tr(T_BROWSE_BOOKS));
	snprintf(g_homeItems[g_nhome++], 100, "%s", tr(T_VERSIONS));
	snprintf(g_homeItems[g_nhome++], 100, "%s", tr(T_DOWNLOAD));
	snprintf(g_homeItems[g_nhome++], 100, "%s", tr(T_SETTINGS));
	snprintf(g_homeItems[g_nhome++], 100, "%s", tr(T_EXIT));
}

// ---- Search & Bookmarks
static void set_rows(int n) { free(g_rows); g_rows = calloc(n + 1, sizeof(Row)); g_nrows = 0; }

static void norm_alnum(const char *s, char *out, int sz)
{
	int j = 0;
	for (int i = 0; s[i] && j < sz - 1; i++) {
		unsigned char ch = (unsigned char)s[i];
		if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')) out[j++] = (char)ch;
		else if (ch >= 'A' && ch <= 'Z') out[j++] = (char)(ch + 32);
	}
	out[j] = 0;
}

static int lev_dist(const char *a, int na, const char *b, int nb)
{
	if (na > 60) na = 60;
	if (nb > 60) nb = 60;
	int p[64], c[64];
	for (int j = 0; j <= nb; j++) p[j] = j;
	for (int i = 1; i <= na; i++) {
		c[0] = i;
		for (int j = 1; j <= nb; j++) {
			int d1 = p[j] + 1, d2 = c[j - 1] + 1, d3 = p[j - 1] + (a[i - 1] != b[j - 1]);
			int m = d1 < d2 ? d1 : d2;
			c[j] = m < d3 ? m : d3;
		}
		memcpy(p, c, (size_t)(nb + 1) * sizeof(int));
	}
	return p[nb];
}

static int book_fuzzy_score(const char *nq, const char *bookName)
{
	char nb[64];
	norm_alnum(bookName, nb, sizeof nb);
	int ql = (int)strlen(nq), bl = (int)strlen(nb);
	if (ql < 2 || bl == 0) return 0;
	if (!strcmp(nq, nb)) return 1000;
	if (!strncmp(nb, nq, (size_t)ql)) return 800 + (100 * ql) / bl;
	if (ql >= 3 && strstr(nb, nq)) return 650 + (100 * ql) / bl;
	if (ql >= 3) {
		int maxD = ql <= 4 ? 1 : (ql <= 7 ? 2 : 3);
		int d = lev_dist(nq, ql, nb, bl);
		if (d <= maxD) return 500 - d * 80 + (50 * ql) / (bl + 1);
	}
	if (ql >= 4 && bl > ql) {
		int pmax = ql <= 5 ? 1 : 2;
		int d = lev_dist(nq, ql, nb, ql);
		if (d <= pmax) return 350 - d * 80;
		if (ql - 1 > 0) {
			int d2 = lev_dist(nq, ql, nb, ql - 1);
			if (d2 <= pmax) return 340 - d2 * 80;
		}
	}
	if (ql >= 3 && nq[0] == nb[0]) {
		int j = 0;
		for (int i = 0; nb[i] && nq[j]; i++) if (nb[i] == nq[j]) j++;
		if (!nq[j]) return 300 + (80 * ql) / bl;
	}
	return 0;
}

static void do_search(void)
{
	char q[80], lq[80];
	if (!ime_input("Search", "", q, sizeof q) || !q[0]) return;
	snprintf(lq, sizeof lq, "%s", q); lower_str(lq);
	Bible *a = &g_bib[0];
	set_rows(400);

	char bookPart[80], nq[64];
	snprintf(bookPart, sizeof bookPart, "%s", lq);
	int blen = (int)strlen(bookPart), optC = 0, optV = 0;
	while (blen > 0 && bookPart[blen - 1] == ' ') bookPart[--blen] = 0;
	int p = blen;
	if (p > 0 && bookPart[p - 1] >= '0' && bookPart[p - 1] <= '9') {
		int n2 = 0, mul = 1;
		while (p > 0 && bookPart[p - 1] >= '0' && bookPart[p - 1] <= '9') { n2 += (bookPart[--p] - '0') * mul; mul *= 10; }
		if (p > 0 && bookPart[p - 1] == ':' && p > 1 && bookPart[p - 2] >= '0' && bookPart[p - 2] <= '9') {
			p--;
			int n1 = 0, mul1 = 1;
			while (p > 0 && bookPart[p - 1] >= '0' && bookPart[p - 1] <= '9') { n1 += (bookPart[--p] - '0') * mul1; mul1 *= 10; }
			if (p > 0 && bookPart[p - 1] == ' ') { optC = n1; optV = n2; while (p > 0 && bookPart[p - 1] == ' ') p--; bookPart[p] = 0; }
		} else if (p > 0 && bookPart[p - 1] == ' ') {
			optC = n2; while (p > 0 && bookPart[p - 1] == ' ') p--; bookPart[p] = 0;
		}
	}
	norm_alnum(bookPart, nq, sizeof nq);

	if ((nq[0] && nq[1]) || strlen(bookPart) >= 2) {
		int mb[73], ms[73], nm = 0, nBooks = nbk();
		for (int b = 1; b <= nBooks; b++) {
			if (a->nCh[b] <= 0) continue;
			const char *bn = book_name(b);
			int sc = nq[0] && nq[1] ? book_fuzzy_score(nq, bn) : 0;
			int scEn = nq[0] && nq[1] ? book_fuzzy_score(nq, BOOKS[b - 1]) : 0;
			if (scEn > sc) sc = scEn;
			if (strlen(bookPart) >= 2 && ci_find(bn, bookPart)) {
				int scNative = !strcmp(bn, bookPart) ? 1000 : 900;
				if (scNative > sc) sc = scNative;
			}
			if (sc > 0) { mb[nm] = b; ms[nm] = sc; nm++; }
		}
		for (int i = 1; i < nm; i++) {
			int kb = mb[i], ks = ms[i], j = i - 1;
			while (j >= 0 && ms[j] < ks) { mb[j + 1] = mb[j]; ms[j + 1] = ms[j]; j--; }
			mb[j + 1] = kb; ms[j + 1] = ks;
		}
		int maxB = nm < 12 ? nm : 12;
		for (int i = 0; i < maxB && g_nrows < 400; i++) {
			int b = mb[i];
			Row *r = &g_rows[g_nrows++];
			r->b = b;
			if (optC > 0 && optC <= a->nCh[b]) {
				r->kind = -11; r->c = optC; r->v = optV > 0 ? optV : 1;
				if (optV > 0) snprintf(r->text, sizeof r->text, "[Book] %s %d:%d", book_name(b), r->c, r->v);
				else snprintf(r->text, sizeof r->text, "[Book] %s %d", book_name(b), r->c);
			} else {
				r->kind = -10; r->c = 1; r->v = 1;
				snprintf(r->text, sizeof r->text, "[Book] %s (%d ch)", book_name(b), a->nCh[b]);
			}
		}
	}

	for (int i = 0; i < a->n && g_nrows < 400; i++)
		if (ci_find(a->v[i].t, lq)) {
			Row *r = &g_rows[g_nrows++];
			r->kind = 0; r->b = a->v[i].b; r->c = a->v[i].c; r->v = a->v[i].v;
			snprintf(r->text, sizeof r->text, "%s %d:%d  %s", book_name(r->b), r->c, r->v, a->v[i].t);
		}
	snprintf(g_msg, sizeof g_msg, "Search: \"%s\"  %d result%s%s", q, g_nrows, g_nrows == 1 ? "" : "s", g_nrows >= 400 ? "+" : "");
	g_listKind = LK_SEARCH; g_sel = g_top = 0; g_screen = S_LIST;
}

static void do_marks_filter(int flt)
{
	g_marksFilter = flt;
	set_rows(g_nmarks + g_nnotes);
	if (flt < 0 || flt == 0 || flt == 1) {
		for (int i = g_nmarks - 1; i >= 0; i--) {
			int k = g_marks[i].kind == 'B' ? 0 : 1;
			if (flt >= 0 && k != flt) continue;
			Row *r = &g_rows[g_nrows++];
			r->b = g_marks[i].b; r->c = g_marks[i].c; r->v = g_marks[i].v;
			r->v2 = g_marks[i].v2 >= g_marks[i].v ? g_marks[i].v2 : g_marks[i].v;
			r->ts = g_marks[i].ts;
			r->kind = k;
			const Verse *v = bible_verse(&g_bib[0], r->b, r->c, r->v);
			if (r->v2 > r->v)
				snprintf(r->text, sizeof r->text, "%s %s %d:%d-%d  %s", k == 0 ? "[Bookmark]" : "[Highlight]", book_name(r->b), r->c, r->v, r->v2, v ? v->t : "");
			else
				snprintf(r->text, sizeof r->text, "%s %s %d:%d  %s", k == 0 ? "[Bookmark]" : "[Highlight]", book_name(r->b), r->c, r->v, v ? v->t : "");
		}
	}
	if (flt < 0 || flt == 2) {
		for (int i = g_nnotes - 1; i >= 0; i--) {
			Row *r = &g_rows[g_nrows++];
			r->b = g_notes[i].b; r->c = g_notes[i].c; r->v = g_notes[i].v; r->v2 = r->v; r->kind = 2;
			snprintf(r->text, sizeof r->text, "[Note] %s %d:%d  %s", book_name(r->b), r->c, r->v, g_notes[i].t);
		}
	}
	const char *hdr = flt == 0 ? "Bookmarks" : flt == 1 ? "Highlights" : flt == 2 ? "Notes" : "Saved: bookmarks, highlights, notes";
	snprintf(g_msg, sizeof g_msg, "%s", hdr);
	g_listKind = LK_MARKS; g_sel = g_top = 0; g_screen = S_LIST;
}
static void do_marks(void) { do_marks_filter(g_marksFilter); }

// ---- Cards Grid
#define CARD_MAX 600
#define CARD_COLS 3
#define CARD_GAP 12
#define CARD_X0 20
#define CARD_W ((SCR_W - 2 * CARD_X0 - (CARD_COLS - 1) * CARD_GAP) / CARD_COLS)
#define CARD_Y0 56
#define CARD_Y1 488
static int g_cardKind, g_cardSel, g_cardScroll, g_cardOpen, g_cardsH, g_ncards;
static int g_cx[CARD_MAX], g_cy[CARD_MAX], g_ch[CARD_MAX];

static const char *card_note(int i)
{
	if (g_cardKind != 2) return NULL;
	int ni = note_find(g_rows[i].b, g_rows[i].c, g_rows[i].v);
	return ni >= 0 ? g_notes[ni].t : NULL;
}
static const char *card_verse(int i)
{
	if (g_rows[i].v2 > g_rows[i].v) {
		static char s_cvBuf[2048];
		int pos = 0;
		s_cvBuf[0] = 0;
		for (int vv = g_rows[i].v; vv <= g_rows[i].v2 && pos < (int)sizeof(s_cvBuf) - 4; vv++) {
			const Verse *v = bible_verse(&g_bib[0], g_rows[i].b, g_rows[i].c, vv);
			if (!v || !v->t) continue;
			int n = snprintf(s_cvBuf + pos, sizeof(s_cvBuf) - pos, "%s%s", pos > 0 ? " " : "", v->t);
			if (n > 0) pos += n < (int)sizeof(s_cvBuf) - pos ? n : (int)sizeof(s_cvBuf) - pos - 1;
		}
		return s_cvBuf[0] ? s_cvBuf : NULL;
	}
	const Verse *v = bible_verse(&g_bib[0], g_rows[i].b, g_rows[i].c, g_rows[i].v);
	return v ? v->t : NULL;
}
static unsigned int card_fill(int i)
{
	if (g_cardKind == 1) {
		int m = is_mark_range('H', g_rows[i].b, g_rows[i].c, g_rows[i].v, g_rows[i].v2);
		int c = m ? g_marks[m - 1].col : hl_col(g_rows[i].b, g_rows[i].c, g_rows[i].v);
		if (c) return hl_rgb(c);
	}
	return card_pal(i);
}
static void layout_cards(void)
{
	int colH[CARD_COLS] = {0};
	g_ncards = g_nrows > CARD_MAX ? CARD_MAX : g_nrows;
	int tw = CARD_W - 32;
	for (int i = 0; i < g_ncards; i++) {
		const char *note = card_note(i), *vt = card_verse(i);
		int h = 16;
		if (note) h += wrap_ex(0, 0, 0, tw, 24, 7, 0, 1.0f, 0, note) * 24 + 10;
		h += 24;
		if (g_cardKind == 0) h += 18;
		if (vt) h += wrap_ex(0, 0, 0, tw, 21, 6, 0, 0.84f, 0, vt) * 21;
		h += 16;
		int c = 0;
		for (int k = 1; k < CARD_COLS; k++) if (colH[k] < colH[c]) c = k;
		g_cx[i] = CARD_X0 + c * (CARD_W + CARD_GAP);
		g_cy[i] = colH[c];
		g_ch[i] = h;
		colH[c] += h + CARD_GAP;
	}
	g_cardsH = 0;
	for (int k = 0; k < CARD_COLS; k++) if (colH[k] > g_cardsH) g_cardsH = colH[k];
}
static void cards_clamp_scroll(void)
{
	int vh = CARD_Y1 - CARD_Y0, mx = g_cardsH - vh;
	if (mx < 0) mx = 0;
	if (g_cardScroll > mx) g_cardScroll = mx;
	if (g_cardScroll < 0) g_cardScroll = 0;
}
static void cards_show_sel(void)
{
	if (g_cardSel < 0 || g_cardSel >= g_ncards) return;
	int vh = CARD_Y1 - CARD_Y0;
	if (g_cy[g_cardSel] < g_cardScroll + 6) g_cardScroll = g_cy[g_cardSel] - 6;
	if (g_cy[g_cardSel] + g_ch[g_cardSel] > g_cardScroll + vh - 6) g_cardScroll = g_cy[g_cardSel] + g_ch[g_cardSel] - vh + 6;
	cards_clamp_scroll();
}
static void build_cards(void)
{
	set_rows(g_nmarks + g_nnotes);
	if (g_cardKind == 2) {
		for (int i = g_nnotes - 1; i >= 0; i--) {
			Row *r = &g_rows[g_nrows++];
			r->b = g_notes[i].b; r->c = g_notes[i].c; r->v = g_notes[i].v; r->v2 = r->v; r->ts = 0; r->kind = 2; r->text[0] = 0;
		}
	} else {
		char want = g_cardKind == 0 ? 'B' : 'H';
		for (int i = g_nmarks - 1; i >= 0; i--) {
			if (g_marks[i].kind != want) continue;
			Row *r = &g_rows[g_nrows++];
			r->b = g_marks[i].b; r->c = g_marks[i].c; r->v = g_marks[i].v;
			r->v2 = g_marks[i].v2 >= g_marks[i].v ? g_marks[i].v2 : g_marks[i].v;
			r->ts = g_marks[i].ts;
			r->kind = g_cardKind; r->text[0] = 0;
		}
	}
	layout_cards();
	if (g_cardSel >= g_ncards) g_cardSel = g_ncards - 1;
	if (g_cardSel < 0) g_cardSel = 0;
	cards_clamp_scroll();
}
static void open_cards(int kind)
{
	g_cardKind = kind; g_cardSel = 0; g_cardScroll = 0; g_cardOpen = 0;
	build_cards();
	g_screen = S_CARDS;
}
static void cards_move(int dir)
{
	int s = g_cardSel;
	if (s < 0 || s >= g_ncards) return;
	int cx0 = g_cx[s] + CARD_W / 2, cy0 = g_cy[s] + g_ch[s] / 2, best = -1, bs = 1 << 30;
	for (int i = 0; i < g_ncards; i++) {
		if (i == s) continue;
		int dx = g_cx[i] + CARD_W / 2 - cx0, dy = g_cy[i] + g_ch[i] / 2 - cy0, prim, sec;
		if (dir == 0) { if (dy >= -8) continue; prim = -dy; sec = abs(dx); }
		else if (dir == 1) { if (dy <= 8) continue; prim = dy; sec = abs(dx); }
		else if (dir == 2) { if (dx >= -8) continue; prim = -dx; sec = abs(dy); }
		else { if (dx <= 8) continue; prim = dx; sec = abs(dy); }
		int sc = prim + sec * 3;
		if (sc < bs) { bs = sc; best = i; }
	}
	if (best >= 0) { g_cardSel = best; cards_show_sel(); }
}
static void card_ref(int i, char *b, int sz)
{
	if (g_rows[i].v2 > g_rows[i].v)
		snprintf(b, sz, "%s %d:%d-%d", book_name(g_rows[i].b), g_rows[i].c, g_rows[i].v, g_rows[i].v2);
	else
		snprintf(b, sz, "%s %d:%d", book_name(g_rows[i].b), g_rows[i].c, g_rows[i].v);
}

static void draw_cards(void)
{
	const char *title = g_cardKind == 0 ? tr(T_BOOKMARKS) : g_cardKind == 1 ? tr(T_HIGHLIGHTS) : tr(T_NOTES);
	bars(title, NULL, NULL);
	if (g_ncards == 0) {
		const char *e = g_cardKind == 0 ? "No bookmarks yet." : g_cardKind == 1 ? "No highlights yet." : "No notes yet.";
		text(480 - twidth(1.0f, e) / 2, 260, col_dim(), 1.0f, e);
	}
	vita2d_enable_clipping();
	vita2d_set_clip_rectangle(0, 46, SCR_W, CARD_Y1 + 4);
	int tw = CARD_W - 32;
	for (int i = 0; i < g_ncards; i++) {
		int x = g_cx[i], y = CARD_Y0 + g_cy[i] - g_cardScroll, h = g_ch[i];
		if (y + h < 44 || y > CARD_Y1 + 6) continue;
		unsigned int fill = card_fill(i);
		if (i == g_cardSel && !g_cardOpen) rrect_border2(x, y, CARD_W, h, 16, col_acc(), fill);
		else rrect_outline(x, y, CARD_W, h, 16, col_border(), fill);
		int ty = y + 16;
		const char *note = card_note(i), *vt = card_verse(i);
		if (note) { int nl = draw_wrapped_text(x + 16, ty + 17, tw, 24, 7, col_fg(), 1.0f, 0, note); ty += nl * 24 + 10; }
		char ref[96]; card_ref(i, ref, sizeof ref);
		text_b(x + 16, ty + 16, col_fg(), 0.84f, ref);
		ty += 24;
		if (g_cardKind == 0) {
			char dt[32]; fmt_date(g_rows[i].ts, dt, sizeof dt);
			text(x + 16, ty + 11, col_dim(), 0.74f, dt);
			ty += 18;
		}
		if (vt) draw_wrapped_text(x + 16, ty + 13, tw, 21, 6, col_dim(), 0.84f, 0, vt);
	}
	vita2d_disable_clipping();
	if (g_cardsH > CARD_Y1 - CARD_Y0) {
		int vh = CARD_Y1 - CARD_Y0, bh = vh * vh / g_cardsH; if (bh < 24) bh = 24;
		int mx = g_cardsH - vh, by = CARD_Y0 + (mx > 0 ? (vh - bh) * g_cardScroll / mx : 0);
		rrect(SCR_W - 9, by, 4, bh, 2, col_dim());
	}
	if (g_cardOpen && g_cardSel >= 0 && g_cardSel < g_ncards) {
		int i = g_cardSel;
		vita2d_draw_rectangle(0, 46, SCR_W, 446, RGBA8(0, 0, 0, 120));
		int x = 100, y = 58, w = 760, h = 424;
		rrect_outline(x, y, w, h, 22, col_border(), card_fill(i));
		int ty = y + 26, cw = w - 56;
		const char *note = card_note(i), *vt = card_verse(i);
		if (note) { int nl = draw_wrapped_text(x + 28, ty + 20, cw, 32, 6, col_fg(), 1.2f, 0, note); ty += nl * 32 + 16; }
		char ref[96]; card_ref(i, ref, sizeof ref);
		text_b(x + 28, ty + 18, col_fg(), 1.0f, ref);
		if (g_cardKind == 0) {
			char dt[40]; fmt_time(g_rows[i].ts, dt, sizeof dt);
			text(x + 28, ty + 40, col_dim(), 0.80f, dt);
			ty += 56;
		} else {
			ty += 38;
		}
		int ml = (y + h - 20 - ty) / 28;
		if (vt && ml > 0) draw_wrapped_text(x + 28, ty + 16, cw, 28, ml, col_fg(), 1.0f, 0, vt);
		draw_bot_bar("{O} Back", g_cardKind == 2 ? "{T} Edit Note" : "{T} Remove", "{X} Jump to Verse", 1);
	} else {
		draw_bot_bar("{O} Home", "{D} Navigate    {X} Open", NULL, 0);
	}
}

static void cards_input(unsigned down, unsigned rep)
{
	unsigned act = down;
	if (g_cardOpen) {
		if (g_tStart) {
			if (g_ty >= 494) {
				if (g_tx < 160) act |= SCE_CTRL_CIRCLE;
				else if (g_tx > SCR_W - 280) act |= SCE_CTRL_CROSS;
				else if (g_tx >= 330 && g_tx <= 630) act |= SCE_CTRL_TRIANGLE;
			} else if (g_tx < 100 || g_tx > 860 || g_ty < 58 || g_ty > 482) act |= SCE_CTRL_CIRCLE;
		}
		int i = g_cardSel;
		if (i < 0 || i >= g_ncards) { g_cardOpen = 0; return; }
		int b = g_rows[i].b, c = g_rows[i].c, v = g_rows[i].v, v2 = g_rows[i].v2, k = g_rows[i].kind;
		if (act & SCE_CTRL_CROSS) { g_cardOpen = 0; g_activeSess = -1; open_chapter(b, c, v); }
		else if (act & SCE_CTRL_TRIANGLE) {
			if (k == 2) {
				note_edit_at(b, c, v);
				build_cards();
				if (note_find(b, c, v) < 0) g_cardOpen = 0;
			} else {
				remove_item(k, b, c, v, v2);
				build_cards();
				g_cardOpen = 0;
			}
		}
		else if (act & SCE_CTRL_CIRCLE) g_cardOpen = 0;
		return;
	}
	if (rep & SCE_CTRL_UP) cards_move(0);
	if (rep & SCE_CTRL_DOWN) cards_move(1);
	if (rep & SCE_CTRL_LEFT) cards_move(2);
	if (rep & SCE_CTRL_RIGHT) cards_move(3);
	static int sY, lY, mv;
	if (g_tStart) {
		sY = lY = g_ty; mv = 0;
		if (g_ty >= 494 && g_tx < 160) act |= SCE_CTRL_CIRCLE;
	} else if (g_tNow) {
		if (abs(g_ty - sY) > 12) mv = 1;
		if (mv) { g_cardScroll -= g_ty - lY; cards_clamp_scroll(); }
		lY = g_ty;
	}
	if (g_tRel && !mv && sY > 48 && sY < CARD_Y1 + 4) {
		int yy = sY - CARD_Y0 + g_cardScroll;
		for (int i = 0; i < g_ncards; i++)
			if (g_tx >= g_cx[i] && g_tx < g_cx[i] + CARD_W && yy >= g_cy[i] && yy < g_cy[i] + g_ch[i]) { g_cardSel = i; act |= SCE_CTRL_CROSS; break; }
	}
	if ((act & SCE_CTRL_CROSS) && g_ncards > 0) g_cardOpen = 1;
	if (act & SCE_CTRL_CIRCLE) go_home();
}

static void draw_note_panel(void)
{
	if (!g_noteShow) return;
	int ni = note_find(g_book, g_chap, g_noteShow);
	if (ni < 0) { g_noteShow = 0; return; }
	vita2d_draw_rectangle(0, 0, SCR_W, SCR_H, RGBA8(0, 0, 0, 120));
	int x = 150, y = 110, w = 660, h = 300;
	rrect_outline(x, y, w, h, 22, col_border(), card_pal(1));
	char ref[96]; snprintf(ref, sizeof ref, "%s %d:%d", book_name(g_book), g_chap, g_noteShow);
	text_b(x + 28, y + 44, col_dim(), 0.9f, ref);
	draw_wrapped_text(x + 28, y + 90, w - 56, 32, 5, col_fg(), 1.15f, 0, g_notes[ni].t);
	pill_h(x + 28, y + h - 58, 38, "{O} Close", 0.9f, 0, col_surf(), col_fg());
	int ew = hint_width(0.9f, "{X} Edit") + 24;
	pill_h(x + w - 28 - ew, y + h - 58, 38, "{X} Edit", 0.9f, 0, col_acc(), col_on_acc());
}
static void note_panel_input(unsigned down)
{
	unsigned act = down;
	int x = 150, y = 110, w = 660, h = 300;
	int cw = hint_width(0.9f, "{O} Close") + 24, ew = hint_width(0.9f, "{X} Edit") + 24;
	if (g_tStart) {
		if (g_tx < x || g_tx > x + w || g_ty < y || g_ty > y + h) act |= SCE_CTRL_CIRCLE;
		else if (g_ty >= y + h - 64) {
			if (g_tx <= x + 28 + cw + 6) act |= SCE_CTRL_CIRCLE;
			else if (g_tx >= x + w - 28 - ew - 6) act |= SCE_CTRL_CROSS;
		}
	}
	int v = g_noteShow;
	if (act & SCE_CTRL_CROSS) {
		g_noteShow = 0;
		note_edit_at(g_book, g_chap, v);
		if (note_find(g_book, g_chap, v) >= 0) g_noteShow = v;
	} else if (act & SCE_CTRL_CIRCLE) g_noteShow = 0;
}

static int votd_get(char *ref, int rs, char *txt, int ts)
{
	SceDateTime t;
	sceRtcGetCurrentClockLocalTime(&t);
	const short *r = VOTD[(t.month * 31 + t.day) % NVOTD];
	const Verse *v = bible_verse(&g_bib[0], r[0], r[1], r[2]);
	if (!v) return 0;
	snprintf(ref, rs, "%s %d:%d", book_name(r[0]), r[1], r[2]);
	snprintf(txt, ts, "%s", v->t);
	return 1;
}

static void draw_home_card(int x, int y, int w, int h, int focused)
{
	rrect_shadow(x, y, w, h, 20);
	if (focused) rrect_border2(x, y, w, h, 20, col_acc(), col_card());
	else rrect_outline(x, y, w, h, 20, col_border(), col_card());
}

static void home_hint_labels(char *ob, char *dm, char *sb)
{
	const char *xl;
	switch (g_homeFocus) {
	case HF_SEARCH: xl = tr(T_SEARCH); break;
	case HF_VER: xl = tr(T_VERSIONS); break;
	case HF_VOTD: xl = g_prim >= 0 ? tr(T_READ) : "Set Up"; break;
	case HF_PLAN: xl = tr(T_OPEN); break;
	case HF_ACT0: xl = g_prim >= 0 ? tr(T_READ) : "Set Up"; break;
	case HF_ACT2: xl = tr(T_VERSIONS); break;
	case HF_ACT3: xl = tr(T_DOWNLOAD); break;
	case HF_ACT4: xl = tr(T_SETTINGS); break;
	case HF_ACT5: xl = tr(T_EXIT); break;
	default: xl = tr(T_OPEN); break;
	}
	snprintf(ob, 48, "{X} %s", xl);
	snprintf(dm, 48, "{E} %s", g_night ? tr(T_LIGHT_MODE) : tr(T_DARK_MODE));
	snprintf(sb, 48, "{T} %s", tr(T_SEARCH));
}

static void draw_home(void)
{
	build_home();

	text_b(24, text_y_center(10, 36, 1.38f), col_fg(), 1.38f, tr(T_APP_TITLE));

	rrect_shadow(325, 10, 310, 36, 18);
	if (g_homeFocus == HF_SEARCH) rrect_border2(325, 10, 310, 36, 18, col_acc(), col_card());
	else rrect_outline(325, 10, 310, 36, 18, col_border(), col_surf());
	draw_ps_btn_col(345, 28, 9, 'T', g_homeFocus == HF_SEARCH ? col_acc() : col_dim());
	draw_ui_icon(UI_IC_SEARCH, 369, 28, 16.0f, g_homeFocus == HF_SEARCH ? col_acc() : col_dim());
	text(385, text_y_center(10, 36, 0.9f), g_homeFocus == HF_SEARCH ? col_fg() : col_dim(), 0.9f, tr(T_SEARCH_PH));

	{
		char r[100];
		if (g_prim >= 0) snprintf(r, sizeof r, "%s %s", g_bib[0].lang, g_bib[0].ver);
		else snprintf(r, sizeof r, "No Bible");
		trunc_fit(r, 0.88f, 220);
		int rw = twidth(0.88f, r) + 32;
		int rx = SCR_W - 24 - rw;
		rrect_shadow(rx, 10, rw, 36, 18);
		rrect(rx, 10, rw, 36, 18, g_homeFocus == HF_VER ? col_acc() : col_pri());
		text_b(rx + (rw - twidth_b(0.88f, r)) / 2, text_y_center(10, 36, 0.88f), g_homeFocus == HF_VER ? col_on_acc() : col_on_pri(), 0.88f, r);
	}

	rrect_shadow(24, 60, 444, 136, 22);
	if (g_homeFocus == HF_VOTD) rrect_border2(24, 60, 444, 136, 22, col_acc(), col_pri());
	else rrect(24, 60, 444, 136, 22, col_pri());
	int vtW = twidth_b(0.72f, tr(T_VOTD)) + 20;
	rrect(42, 72, vtW, 22, 11, col_acc());
	text_b(52, text_y_center(72, 22, 0.72f), col_on_acc(), 0.72f, tr(T_VOTD));
	char ref[80], tx[400];
	if (g_prim < 0) {
		draw_wrapped_text(44, 122, 404, 24, 2, col_on_pri(), 0.92f, 0, "No Bible installed yet. Choose Import or Setup / Import Bible to get started.");
	} else if (votd_get(ref, sizeof ref, tx, sizeof tx)) {
		char q[420], l1[240], l2[240];
		snprintf(q, sizeof q, "\"%s\"", tx);
		int maxw = 404;
		unsigned int vSub = col_on_pri_sub();
		if (twidth_serif(1.0f, q, 0) <= maxw) {
			text_serif(44, 126, col_on_pri(), 1.0f, q, 0);
			char rf[96]; snprintf(rf, sizeof rf, "- %s", ref);
			text_serif(44, 158, vSub, 0.9f, rf, 0);
		} else {
			int len = strlen(q), cut = len;
			snprintf(l1, sizeof l1, "%s", q);
			while (cut > 0 && twidth_serif(0.94f, l1, 0) > maxw) {
				cut--;
				while (cut > 0 && q[cut] != ' ') cut--;
				memcpy(l1, q, cut); l1[cut] = 0;
			}
			snprintf(l2, sizeof l2, "%s", cut < len ? q + cut + 1 : "");
			trunc_fit(l2, 0.94f, maxw);
			text_serif(44, 120, col_on_pri(), 0.94f, l1, 0);
			if (l2[0]) text_serif(44, 146, col_on_pri(), 0.94f, l2, 0);
			char rf[96]; snprintf(rf, sizeof rf, "- %s", ref);
			text_serif(44, 176, vSub, 0.86f, rf, 0);
		}
	}

	text_b(28, 222, col_dim(), 0.78f, tr(T_QUICK_CARDS));
	char ps[80];

	draw_home_card(24, 234, 214, 112, g_homeFocus == HF_PLAN);
	{
		char rgt[64];
		snprintf(rgt, sizeof rgt, "%s", tr(T_READING_PLAN));
		trunc_fit_b(rgt, 0.84f, 148);
		text_b(40, 260, col_dim(), 0.84f, rgt);
	}
	rrect(194, 246, 30, 30, 15, g_homeFocus == HF_PLAN ? col_acc() : col_pri());
	draw_ui_icon(UI_IC_LIST, 209, 261, 16.0f, g_homeFocus == HF_PLAN ? col_on_acc() : col_on_pri());
	snprintf(ps, sizeof ps, "%d", GUIDE_COUNT);
	text_b(40, 304, col_fg(), 1.6f, ps);
	text(40, 332, col_dim(), 0.8f, gtr(GT_GUIDES));

	int nBkm = count_marks_kind('B');
	draw_home_card(254, 234, 214, 112, g_homeFocus == HF_BOOKMARKS);
	text_b(270, 260, col_dim(), 0.84f, tr(T_BOOKMARKS));
	rrect(424, 246, 30, 30, 15, g_homeFocus == HF_BOOKMARKS ? col_acc() : col_pri());
	draw_bookmark_icon(434, 254, 1, g_homeFocus == HF_BOOKMARKS ? col_on_acc() : col_on_pri());
	snprintf(ps, sizeof ps, "%d", nBkm);
	text_b(270, 304, col_fg(), 1.6f, ps);
	text(270, 332, col_dim(), 0.8f, tr(T_SAVED));

	draw_home_card(24, 360, 214, 112, g_homeFocus == HF_NOTES);
	text_b(40, 386, col_dim(), 0.84f, tr(T_NOTES));
	rrect(194, 372, 30, 30, 15, g_homeFocus == HF_NOTES ? col_acc() : col_pri());
	draw_note_icon(203, 380, g_homeFocus == HF_NOTES ? col_on_acc() : col_on_pri());
	snprintf(ps, sizeof ps, "%d", g_nnotes);
	text_b(40, 430, col_fg(), 1.6f, ps);
	text(40, 458, col_dim(), 0.8f, tr(T_SAVED));

	int nHl = count_marks_kind('H');
	draw_home_card(254, 360, 214, 112, g_homeFocus == HF_HIGHLIGHTS);
	text_b(270, 386, col_dim(), 0.84f, tr(T_HIGHLIGHTS));
	rrect(424, 372, 30, 30, 15, g_homeFocus == HF_HIGHLIGHTS ? col_acc() : col_pri());
	draw_highlight_icon(433, 380, g_homeFocus == HF_HIGHLIGHTS ? col_on_acc() : col_on_pri());
	snprintf(ps, sizeof ps, "%d", nHl);
	text_b(270, 430, col_fg(), 1.6f, ps);
	text(270, 458, col_dim(), 0.8f, tr(T_SAVED));

	static const int menuIcons[6] = {UI_IC_PLAY, UI_IC_LIST, UI_IC_LAYOUT, UI_IC_DOWNLOAD, UI_IC_GEAR, UI_IC_POWER};
	int ay0 = 66, arowh = 70, apillH = 56;
	for (int i = 0; i < g_nhome; i++) {
		int y = ay0 + i * arowh;
		int focused = (g_homeFocus == HF_ACT0 + i);
		rrect_shadow(496, y, 440, apillH, apillH / 2);
		if (focused) rrect(496, y, 440, apillH, apillH / 2, col_pri());
		else rrect_outline(496, y, 440, apillH, apillH / 2, col_border(), col_card());
		unsigned int tCol = focused ? col_on_pri() : col_fg();
		unsigned int sCol = focused ? col_on_pri_sub() : col_dim();
		unsigned int v2Col = focused ? col_on_pri_acc() : col_cmp_alt();
		draw_ui_icon(menuIcons[i < 6 ? i : 0], 524, y + apillH / 2, 20.0f, focused ? col_acc() : col_dim());
		int ty = text_y_center(y, apillH, 1.1f);
		if (i == 2) {
			int cx = 546;
			char pre[64]; snprintf(pre, sizeof pre, "%s (", tr(T_VERSIONS));
			text_b(cx, ty, tCol, 1.1f, pre);
			cx += twidth_b(1.1f, pre);
			char v1[48]; snprintf(v1, sizeof v1, "%s", g_prim >= 0 ? g_bib[0].ver : "-");
			trunc_fit(v1, 1.1f, 95);
			text_b(cx, ty, tCol, 1.1f, v1);
			cx += twidth_b(1.1f, v1);
			if (g_cmp >= 0) {
				char v2[48]; snprintf(v2, sizeof v2, "%s", g_bib[1].ver);
				trunc_fit(v2, 1.1f, 95);
				text(cx, ty, sCol, 1.1f, " + ");
				cx += twidth(1.1f, " + ");
				text_b(cx, ty, v2Col, 1.1f, v2);
				cx += twidth_b(1.1f, v2);
			}
			text_b(cx, ty, tCol, 1.1f, ")");
		} else {
			char tmp[120]; snprintf(tmp, sizeof tmp, "%s", g_homeItems[i]);
			trunc_fit(tmp, 1.1f, 368);
			text_b(546, ty, tCol, 1.1f, tmp);
		}
	}

	vita2d_draw_rectangle(0, 492, SCR_W, 1, col_border());
	char ob[48], dm[48], sb[48];
	home_hint_labels(ob, dm, sb);
	int dw = hint_width(0.88f, dm) + 24;
	int sw = hint_width(0.88f, sb) + 24;
	int ow = hint_width(0.88f, ob) + 24;
	int ox = SCR_W - 18 - ow;
	int sx = ox - 10 - sw;
	pill_w(18, 501, dw, 34, dm, 0.88f, col_border(), col_surf(), col_fg());
	if (g_homeFocus != HF_SEARCH) pill_w(sx, 501, sw, 34, sb, 0.88f, col_border(), col_surf(), col_fg());
	pill_w(ox, 501, ow, 34, ob, 0.88f, 0, col_pri(), col_on_pri());
	if (g_ui == 2) draw_overlay();
	if (g_votdPop && g_prim >= 0) {
		vita2d_draw_rectangle(0, 0, SCR_W, SCR_H, RGBA8(0, 0, 0, 140));
		int bx = 44, by = 34, bw = SCR_W - 88, bh = SCR_H - 68;
		rrect_shadow(bx, by, bw, bh, 24);
		rrect_outline(bx, by, bw, bh, 24, col_border(), col_card());
		int bW = twidth_b(0.94f, tr(T_VOTD)) + 26;
		rrect(bx + 28, by + 22, bW, 32, 16, col_acc());
		text_b(bx + 41, text_y_center(by + 22, 32, 0.94f), col_on_acc(), 0.94f, tr(T_VOTD));
		char vref[80], vtxt[640], verLbl[96];
		if (votd_get(vref, sizeof vref, vtxt, sizeof vtxt)) {
			snprintf(verLbl, sizeof verLbl, "%s (%s)", vref, g_bib[0].ver);
			trunc_fit_b(verLbl, 1.22f, bw - bW - 76);
			text_b(bx + bw - 28 - twidth_b(1.22f, verLbl), text_y_center(by + 22, 32, 1.22f), col_acc(), 1.22f, verLbl);
			vita2d_draw_rectangle(bx + 28, by + 70, bw - 56, 1, col_border());
			char qbuf[660];
			snprintf(qbuf, sizeof qbuf, "\"%s\"", vtxt);
			int nl = wrap_ex(0, 0, 0, bw - 72, 42, 8, 0, 1.62f, 0, qbuf);
			if (nl <= 7) draw_wrapped_text(bx + 36, by + 118, bw - 72, 42, 7, col_fg(), 1.62f, 0, qbuf);
			else draw_wrapped_text(bx + 36, by + 112, bw - 72, 36, 9, col_fg(), 1.38f, 0, qbuf);
		}
		vita2d_draw_rectangle(bx + 28, by + bh - 72, bw - 56, 1, col_border());
		char lb[48], rb[64];
		snprintf(lb, sizeof lb, "{O} %s", tr(T_CLOSE));
		snprintf(rb, sizeof rb, "{X} %s", gtr(GT_OPEN_READER));
		pill_h(bx + 28, by + bh - 56, 40, lb, 1.00f, 0, col_surf(), col_fg());
		int rw = hint_width(1.00f, rb) + 30;
		pill_w(bx + bw - 28 - rw, by + bh - 56, rw, 40, rb, 1.00f, 0, col_acc(), col_on_acc());
	}
}

static void draw_settings_screen(void)
{
	char lb[48], sc[64];
	snprintf(lb, sizeof lb, "{O} %s", tr(T_BACK));
	snprintf(sc, sizeof sc, "{D} Navigate    {X} %s", g_sel == 2 ? "Check" : "Change");
	bars(tr(T_SETTINGS), NULL, NULL);
	rrect_outline(20, 50, SCR_W - 40, 432, 18, col_border(), col_card());
	const char *labs[3] = {tr(T_APP_LANG), tr(T_THEME), tr(T_UPDATE)};
	for (int i = 0; i < 3; i++) {
		int y = 78 + i * 70, by = text_y_center(y, 54, 1.08f);
		int act = (i == g_sel);
		if (act) rrect(40, y, SCR_W - 80, 54, 27, col_sel());
		text_b(66, by, col_fg(), 1.08f, labs[i]);
		if (i == 0) {
			draw_choice_pill(644, y + 10, 252, 34, APP_LANG_NAMES[g_appLang], 0.98f, col_fg(), act);
		} else if (i == 1) {
			draw_choice_pill(644, y + 10, 252, 34, THEME_NAMES[g_theme < 0 || g_theme >= NTHEMES ? 0 : g_theme], 0.98f, col_fg(), act);
		} else {
			const char *val = tr(T_UPDATE_SOON);
			text(892 - twidth(0.95f, val), by, col_dim(), 0.95f, val);
		}
	}
	draw_bot_bar(lb, sc, NULL, 0);
}

static void delete_installed(int i)
{
	char path[200], l1[120];
	snprintf(l1, sizeof l1, "Delete %s %s from this Vita?", g_inst[i].lang, g_inst[i].ver);
	if (!message_box(l1, "You can download it again later.", 1)) return;
	snprintf(path, sizeof path, DATA_DIR "/%s", g_inst[i].file);
	char cur[96] = "", cmp[96] = "";
	if (g_prim >= 0) snprintf(cur, sizeof cur, "%s", g_inst[g_prim].file);
	if (g_cmp >= 0) snprintf(cmp, sizeof cmp, "%s", g_inst[g_cmp].file);
	int wasPrim = g_prim == i;
	sceIoRemove(path);
	scan_installed();
	g_prim = -1; g_cmp = -1;
	if (wasPrim) bible_free(&g_bib[0]);
	else if (cur[0]) g_prim = find_installed(cur);
	if (cmp[0] && strcmp(cmp, g_inst[i < g_ninst ? i : 0].file) && find_installed(cmp) >= 0) set_compare(find_installed(cmp)); else bible_free(&g_bib[1]);
	if (wasPrim && g_ninst > 0) set_primary(0);
}

static void enter_picker(void)
{
	if (g_screen >= 0 && g_screen < 14 && g_screen != S_READ && g_screen != S_HOME && g_screen != S_SETUP)
		save_screen_pos(g_screen);
	g_filter[0] = 0; g_curLang = -1; g_curLangName[0] = 0;
	build_langs();
	g_prevScreen = g_screen;
	g_screen = S_LANG;
	if (g_scrInit[S_LANG]) { g_sel = g_scrSel[S_LANG]; g_top = g_scrTop[S_LANG]; }
	else { g_sel = 0; g_top = 0; }
	int maxL = g_nlangs + LANG_OFF() - 1;
	if (g_sel > maxL) g_sel = maxL >= 0 ? maxL : 0;
	if (g_top > g_sel) g_top = g_sel;
}

static void go_home(void)
{
	if (g_screen == S_READ && g_activeSess >= 0) {
		sess_sync_active();
		g_activeSess = -1;
		save_all();
	} else {
		g_activeSess = -1;
	}
	if (g_screen >= 0 && g_screen < 14 && g_screen != S_READ && g_screen != S_HOME && g_screen != S_SETUP)
		save_screen_pos(g_screen);
	g_prevScreen = g_screen;
	g_inSetup = 0; g_setupFromHome = 0;
	g_verseBar = 0; g_sel = g_top = 0; g_screen = S_HOME;
}

static void enter_setup(int fromHome)
{
	g_inSetup = 1; g_setupFromHome = fromHome; g_setupHasBack = 0; g_setupSel = 0;
	g_prevScreen = g_screen;
	g_screen = S_SETUP;
}

// ---- Reading Guide
static char *guide_next_line(char **p)
{
	if (!p || !*p || !**p) return NULL;
	char *start = *p;
	char *nl = strchr(start, '\n');
	if (nl) {
		*nl = 0;
		if (nl > start && nl[-1] == '\r') nl[-1] = 0;
		*p = nl + 1;
	} else {
		size_t n = strlen(start);
		if (n > 0 && start[n - 1] == '\r') start[n - 1] = 0;
		*p = start + n;
	}
	return start;
}

static void guide_ensure_lang(void)
{
	if (g_guideLoadedLang == g_appLang) return;
	free(g_guideLangBuf);
	g_guideLangBuf = NULL;
	for (int k = 0; k < GT_COUNT; k++) g_guideUi[k] = GUIDE_UI_EN[k];
	memcpy(g_guideCur, GUIDE_LESSONS, sizeof g_guideCur);
	g_guideLoadedLang = g_appLang;
	if (g_appLang <= 0 || g_appLang >= N_APP_LANGS) return;

	char path[64];
	snprintf(path, sizeof path, "app0:data/guide/g%02d.txt", g_appLang);
	unsigned int sz = 0;
	unsigned char *raw = load_file_mem(path, &sz);
	if (!raw) return;
	char *buf = malloc((size_t)sz + 2);
	if (!buf) { free(raw); return; }
	memcpy(buf, raw, sz);
	buf[sz] = 0;
	buf[sz + 1] = 0;
	free(raw);
	g_guideLangBuf = buf;

	char *p = buf;
	if ((unsigned char)p[0] == 0xEF && (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF) p += 3;

	for (int k = 0; k < GT_COUNT; k++) {
		char *ln = guide_next_line(&p);
		if (!ln) return;
		if (ln[0]) g_guideUi[k] = ln;
	}
	for (int i = 0; i < GUIDE_COUNT; i++) {
		char *ln = guide_next_line(&p);
		if (!ln) return;
		if (ln[0]) g_guideCur[i].title = ln;
		for (int v = 0; v < g_guideCur[i].nVerses; v++) {
			char *c = guide_next_line(&p);
			char *r = guide_next_line(&p);
			if (!c || !r) return;
			if (c[0]) g_guideCur[i].verses[v].ctx = c;
			if (r[0]) g_guideCur[i].verses[v].readMore = r;
		}
		char *obs = guide_next_line(&p);
		char *tru = guide_next_line(&p);
		char *app = guide_next_line(&p);
		char *ref = guide_next_line(&p);
		char *pry = guide_next_line(&p);
		if (!obs || !tru || !app || !ref || !pry) return;
		if (obs[0]) g_guideCur[i].observe = obs;
		if (tru[0]) g_guideCur[i].truth = tru;
		if (app[0]) g_guideCur[i].apply = app;
		if (ref[0]) g_guideCur[i].reflect = ref;
		if (pry[0]) g_guideCur[i].pray = pry;
	}
}

static const char *gtr(int id)
{
	guide_ensure_lang();
	if (id < 0 || id >= GT_COUNT) return "";
	return g_guideUi[id];
}

static const GuideLesson *guide_lesson(int idx)
{
	guide_ensure_lang();
	if (idx < 0 || idx >= GUIDE_COUNT) idx = 0;
	return &g_guideCur[idx];
}

static int guide_fetch_verse(int b, int c, int v1, int v2, char *out, int sz)
{
	out[0] = 0;
	if (g_prim < 0) return 0;
	int pos = 0;
	for (int vv = v1; vv <= v2 && pos < sz - 4; vv++) {
		const Verse *v = bible_verse(&g_bib[0], b, c, vv);
		if (!v || !v->t) continue;
		int n = snprintf(out + pos, sz - pos, "%s%s", pos > 0 ? " " : "", v->t);
		if (n > 0) pos += n < (sz - pos) ? n : (sz - pos - 1);
	}
	return pos > 0;
}

static void guide_lesson_layout(int draw)
{
	const GuideLesson *L = guide_lesson(g_guideIdx);
	int x = 24, w = SCR_W - 58, tw = w - 28;
	int cy = 54, ci = 0;

	if (draw) {
		bars(L->title, g_prim >= 0 ? g_bib[0].ver : NULL, NULL);
		vita2d_enable_clipping();
		vita2d_set_clip_rectangle(0, 46, SCR_W, 488);
	}

	if (draw && cy - g_glScroll >= 28 && cy - g_glScroll <= 506)
		text_b(x + 4, cy - g_glScroll + 17, col_acc(), 0.94f, gtr(GT_H_READ));
	cy += 26;

	for (int i = 0; i < L->nVerses; i++) {
		const GuideVerse *v = &L->verses[i];
		char vtxt[1024], qbuf[1040], ref[96];
		int hasV = guide_fetch_verse(v->b, v->c, v->v1, v->v2, vtxt, sizeof vtxt);
		if (hasV) snprintf(qbuf, sizeof qbuf, "\"%s\"", vtxt);
		else snprintf(qbuf, sizeof qbuf, "%s", gtr(GT_NO_VERSE));
		if (v->v2 > v->v1) snprintf(ref, sizeof ref, "%s %d:%d-%d", book_name(v->b), v->c, v->v1, v->v2);
		else snprintf(ref, sizeof ref, "%s %d:%d", book_name(v->b), v->c, v->v1);

		int nlV = wrap_ex(0, 0, 0, tw, 26, 20, 0, 1.10f, 0, qbuf);
		int nlC = v->ctx[0] ? wrap_ex(0, 0, 0, tw, 24, 18, 0, 0.98f, 0, v->ctx) : 0;
		int nlR = v->readMore[0] ? wrap_ex(0, 0, 0, tw, 22, 6, 0, 0.92f, 0, v->readMore) : 0;
		int ch = 14 + nlV * 26 + 26 + (nlC ? 6 + nlC * 24 : 0) + (nlR ? 4 + nlR * 22 : 0) + 14;

		g_glCardY[ci] = cy;
		g_glCardH[ci] = ch;
		int focused = (ci == g_glSel);
		int sy = cy - g_glScroll;
		if (draw && sy + ch >= 46 && sy <= 488) {
			if (focused) rrect_border2(x, sy, w, ch, 14, col_acc(), col_sel());
			else rrect_outline(x, sy, w, ch, 14, col_border(), col_card());
			int ty = sy + 14;
			draw_wrapped_text(x + 14, ty + 18, tw, 26, 20, hasV ? col_fg() : col_dim(), 1.10f, 0, qbuf);
			ty += nlV * 26 + 6;
			text_b(x + 14, ty + 16, col_acc(), 1.00f, ref);
			if (focused && g_prim >= 0) {
				const char *oh = gtr(GT_OPEN_READER);
				text_b(x + w - 14 - twidth_b(0.88f, oh), ty + 16, col_acc(), 0.88f, oh);
			}
			ty += 26;
			if (nlC) {
				draw_wrapped_text(x + 14, ty + 16, tw, 24, 18, col_dim(), 0.98f, 0, v->ctx);
				ty += nlC * 24 + 4;
			}
			if (nlR) draw_wrapped_text(x + 14, ty + 15, tw, 22, 6, col_dim(), 0.92f, 0, v->readMore);
		}
		ci++;
		cy += ch + 10;
	}

	const char *hdrs[6] = {gtr(GT_H_OBSERVE), gtr(GT_H_TRUTH), gtr(GT_H_APPLY), gtr(GT_H_REFLECT), gtr(GT_H_PRAY), gtr(GT_H_NOTES)};
	const char *subs[6] = {gtr(GT_S_OBSERVE), gtr(GT_S_TRUTH), gtr(GT_S_APPLY), gtr(GT_S_REFLECT), NULL, NULL};
	const char *bodies[6] = {
		L->observe, L->truth, L->apply, L->reflect, L->pray,
		g_guideNotes[g_guideIdx][0] ? g_guideNotes[g_guideIdx] : gtr(GT_NOTES_PH)
	};
	for (int s = 0; s < 6; s++) {
		cy += 4;
		if (draw && cy - g_glScroll >= 28 && cy - g_glScroll <= 506)
			text_b(x + 4, cy - g_glScroll + 17, col_acc(), 0.94f, hdrs[s]);
		cy += 26;

		int isItalic = (s == 1 || s == 4);
		int isEmptyNote = (s == 5 && !g_guideNotes[g_guideIdx][0]);
		int bx = (s == 1) ? (x + 18) : (x + 14);
		int bw = (s == 1) ? (w - 32) : tw;
		int nlB = wrap_ex(0, 0, 0, bw, 26, 20, 0, 1.08f, isItalic ? 2 : 0, bodies[s]);
		int ch = 14 + (subs[s] ? 26 : 0) + nlB * 26 + 14;
		if (s == 5 && ch < 76) ch = 76;

		g_glCardY[ci] = cy;
		g_glCardH[ci] = ch;
		int focused = (ci == g_glSel);
		int sy = cy - g_glScroll;
		if (draw && sy + ch >= 46 && sy <= 488) {
			if (focused) rrect_border2(x, sy, w, ch, 14, col_acc(), col_sel());
			else rrect_outline(x, sy, w, ch, 14, col_border(), col_card());
			if (s == 1) rrect(x + 2, sy + 6, 4, ch - 12, 2, col_acc());
			int ty = sy + 14;
			if (subs[s]) {
				text_b(bx, ty + 16, col_acc(), 0.96f, subs[s]);
				if (s == 5 && focused) {
					const char *eh = gtr(GT_EDIT);
					text_b(x + w - 14 - twidth_b(0.88f, eh), ty + 16, col_acc(), 0.88f, eh);
				}
				ty += 26;
			} else if (s == 5 && focused) {
				const char *eh = gtr(GT_EDIT);
				text_b(x + w - 14 - twidth_b(0.88f, eh), ty + 16, col_acc(), 0.88f, eh);
			}
			draw_wrapped_text(bx, ty + 18, bw, 26, 20, isEmptyNote ? col_dim() : col_fg(), 1.08f, isItalic ? 2 : 0, bodies[s]);
		}
		ci++;
		cy += ch + 10;
	}

	g_glCardCount = ci;

	const char *crisis = gtr(GT_CRISIS);
	int nlCr = wrap_ex(0, 0, 0, tw, 23, 6, 0, 0.92f, 0, crisis);
	cy += 6;
	if (draw && cy - g_glScroll <= 488) {
		vita2d_draw_rectangle(x, cy - g_glScroll, w, 1, col_border());
		draw_wrapped_text(x + 4, cy - g_glScroll + 22, tw, 23, 6, col_dim(), 0.92f, 0, crisis);
	}
	cy += 18 + nlCr * 23 + 12;

	g_glMaxScroll = cy - 486;
	if (g_glMaxScroll < 0) g_glMaxScroll = 0;

	if (draw) {
		vita2d_disable_clipping();
		if (g_glMaxScroll > 0) {
			int vh = 436, tot = 486 + g_glMaxScroll - 50;
			int bh = (vh * vh) / tot;
			if (bh < 24) bh = 24;
			int by = 50 + ((vh - bh) * g_glScroll) / g_glMaxScroll;
			rrect(SCR_W - 14, 50, 4, vh, 2, col_surf());
			rrect(SCR_W - 14, by, 4, bh, 2, col_dim());
		}
		char lb[48], cb[96], rb[48];
		snprintf(lb, sizeof lb, "{O} %s", tr(T_BACK));
		snprintf(cb, sizeof cb, "{D} %s    {T} %s", gtr(GT_NAVIGATE), gtr(GT_MY_NOTES));
		if (g_glSel < L->nVerses && g_prim >= 0) snprintf(rb, sizeof rb, "{X} %s", gtr(GT_OPEN_VERSE));
		else if (g_glSel == L->nVerses + 5) snprintf(rb, sizeof rb, "{X} %s", gtr(GT_EDIT_NOTE));
		else rb[0] = 0;
		draw_bot_bar(lb, cb, rb[0] ? rb : NULL, 1);
	}
}

static void open_guide_lesson(int idx)
{
	if (idx < 0 || idx >= GUIDE_COUNT) return;
	g_guideIdx = idx;
	g_glSel = 0;
	g_glScroll = 0;
	guide_lesson_layout(0);
	g_screen = S_GUIDE_LESSON;
}

static void draw_guide(void)
{
	bars(tr(T_READING_PLAN), NULL, NULL);
	if (g_guideSel < 0 || g_guideSel >= GUIDE_COUNT) g_guideSel = 0;

	const GuideLesson *gn = guide_lesson(0);
	int gnFoc = (g_guideSel == 0);
	rrect_shadow(20, 52, SCR_W - 40, 80, 18);
	if (gnFoc) rrect_border2(20, 52, SCR_W - 40, 80, 18, col_fg(), col_acc());
	else rrect_border2(20, 52, SCR_W - 40, 80, 18, col_acc(), col_card());

	char actL[48];
	snprintf(actL, sizeof actL, "{X} %s", tr(T_OPEN));
	int aw = hint_width(0.92f, actL) + 28;
	pill_w(SCR_W - 38 - aw, 74, aw, 36, actL, 0.92f, 0, gnFoc ? col_card() : col_acc(), gnFoc ? col_acc() : col_on_acc());
	if (g_guideNotes[0][0]) rrect(SCR_W - 56 - aw, 88, 8, 8, 4, gnFoc ? col_on_acc() : col_acc());

	char gnTitle[128], gnSub[200];
	snprintf(gnTitle, sizeof gnTitle, "%s", gn->title);
	trunc_fit_b(gnTitle, 1.44f, SCR_W - 104 - aw);
	text_b(40, 84, gnFoc ? col_on_acc() : col_acc(), 1.44f, gnTitle);

	snprintf(gnSub, sizeof gnSub, "%s", gtr(GT_GOOD_NEWS_SUB));
	trunc_fit(gnSub, 0.94f, SCR_W - 104 - aw);
	text(40, 114, gnFoc ? col_on_acc() : col_dim(), 0.94f, gnSub);

	char prompt[160];
	snprintf(prompt, sizeof prompt, "%s", gtr(GT_HUB_PROMPT));
	trunc_fit_b(prompt, 1.00f, SCR_W - 48);
	text_b(24, 158, col_dim(), 1.00f, prompt);

	int cols = 4, cw = 222, ch = 54, gx = 10, gy = 10, x0 = 20, y0 = 170;
	for (int i = 1; i < GUIDE_COUNT; i++) {
		int gi = i - 1;
		int col = gi % cols, row = gi / cols;
		int x = x0 + col * (cw + gx), y = y0 + row * (ch + gy);
		int foc = (g_guideSel == i);
		rrect_shadow(x, y, cw, ch, 16);
		if (foc) rrect_border2(x, y, cw, ch, 16, col_acc(), col_sel());
		else rrect_outline(x, y, cw, ch, 16, col_border(), col_card());

		unsigned int tc = foc ? col_acc() : col_fg();
		char lbl[96];
		snprintf(lbl, sizeof lbl, "%s", guide_lesson(i)->title);
		float sc = 1.14f;
		if ((foc ? twidth_b(sc, lbl) : twidth(sc, lbl)) > cw - 26) {
			sc = 1.00f;
			if (foc) trunc_fit_b(lbl, sc, cw - 26);
			else trunc_fit(lbl, sc, cw - 26);
		}
		int tw = foc ? twidth_b(sc, lbl) : twidth(sc, lbl);
		if (foc) text_b(x + (cw - tw) / 2, text_y_center(y, ch, sc), tc, sc, lbl);
		else text(x + (cw - tw) / 2, text_y_center(y, ch, sc), tc, sc, lbl);
		if (g_guideNotes[i][0]) rrect(x + cw - 16, y + ch / 2 - 3, 6, 6, 3, col_acc());
	}

	char lb[48], cb[96];
	snprintf(lb, sizeof lb, "{O} %s", tr(T_HOME));
	snprintf(cb, sizeof cb, "{D} %s    {X} %s", gtr(GT_NAVIGATE), tr(T_OPEN));
	draw_bot_bar(lb, cb, NULL, 0);
}

static void draw_guide_lesson(void)
{
	guide_lesson_layout(1);
}

static void guide_input(unsigned down, unsigned rep)
{
	unsigned act = down;
	if (g_guideSel < 0) g_guideSel = 0;
	if (g_guideSel >= GUIDE_COUNT) g_guideSel = GUIDE_COUNT - 1;
	if (rep & SCE_CTRL_UP) {
		if (g_guideSel >= 5) g_guideSel -= 4;
		else if (g_guideSel >= 1) { g_guideCol = g_guideSel - 1; g_guideSel = 0; }
	}
	if (rep & SCE_CTRL_DOWN) {
		if (g_guideSel == 0) g_guideSel = 1 + (g_guideCol >= 0 && g_guideCol < 4 ? g_guideCol : 0);
		else if (g_guideSel + 4 < GUIDE_COUNT) g_guideSel += 4;
		else if (g_guideSel == 16) g_guideSel = GUIDE_COUNT - 1;
	}
	if (rep & SCE_CTRL_LEFT) {
		if (g_guideSel >= 1 && ((g_guideSel - 1) % 4) > 0) g_guideSel--;
	}
	if (rep & SCE_CTRL_RIGHT) {
		if (g_guideSel >= 1 && ((g_guideSel - 1) % 4) < 3 && g_guideSel + 1 < GUIDE_COUNT) g_guideSel++;
	}
	if (g_guideSel >= 1) g_guideCol = (g_guideSel - 1) % 4;
	if (g_tStart) {
		if (g_ty >= 494 && g_tx < 180) act |= SCE_CTRL_CIRCLE;
		else if (g_tx >= 20 && g_tx <= SCR_W - 20 && g_ty >= 52 && g_ty <= 132) {
			g_guideSel = 0;
			act |= SCE_CTRL_CROSS;
		} else {
			int cols = 4, cw = 222, ch = 54, gx = 10, gy = 10, x0 = 20, y0 = 170;
			for (int i = 1; i < GUIDE_COUNT; i++) {
				int gi = i - 1;
				int x = x0 + (gi % cols) * (cw + gx), y = y0 + (gi / cols) * (ch + gy);
				if (g_tx >= x && g_tx < x + cw && g_ty >= y && g_ty < y + ch) {
					g_guideSel = i;
					g_guideCol = gi % cols;
					act |= SCE_CTRL_CROSS;
					break;
				}
			}
		}
	}
	if (act & SCE_CTRL_CROSS) {
		open_guide_lesson(g_guideSel);
		return;
	}
	if (act & SCE_CTRL_CIRCLE) go_home();
}

static void guide_lesson_input(unsigned down, unsigned rep, const SceCtrlData *pad)
{
	unsigned act = down;
	const GuideLesson *L = guide_lesson(g_guideIdx);
	if (g_glCardCount <= 0) guide_lesson_layout(0);

	if (rep & SCE_CTRL_UP && g_glSel > 0) {
		g_glSel--;
		int topY = g_glCardY[g_glSel] - 80;
		if (topY < 0) topY = 0;
		if (topY < g_glScroll) g_glScroll = topY;
	}
	if (rep & SCE_CTRL_DOWN && g_glSel + 1 < g_glCardCount) {
		g_glSel++;
		int botY = g_glCardY[g_glSel] + g_glCardH[g_glSel] + 10;
		if (botY - g_glScroll > 482) g_glScroll = botY - 482;
	}
	int ay = (int)pad->ry - 128;
	if (ay > 24 || ay < -24) g_glScroll += ay / 5;

	static int sY, lY, mv;
	if (g_tStart) {
		sY = lY = g_ty; mv = 0;
		if (g_ty >= 494) {
			if (g_tx < 210) act |= SCE_CTRL_CIRCLE;
			else if (g_tx >= 300 && g_tx <= 680) act |= SCE_CTRL_TRIANGLE;
			else if (g_tx > SCR_W - 220) act |= SCE_CTRL_CROSS;
		}
	} else if (g_tNow) {
		if (abs(g_ty - sY) > 12) mv = 1;
		if (mv) g_glScroll -= g_ty - lY;
		lY = g_ty;
	}
	if (g_tRel && !mv && sY >= 48 && sY <= 488) {
		int yy = sY + g_glScroll;
		for (int i = 0; i < g_glCardCount; i++) {
			if (g_tx >= 24 && g_tx <= SCR_W - 34 && yy >= g_glCardY[i] && yy < g_glCardY[i] + g_glCardH[i]) {
				g_glSel = i;
				if (i < L->nVerses || i == L->nVerses + 5) act |= SCE_CTRL_CROSS;
				break;
			}
		}
	}

	if (g_glScroll < 0) g_glScroll = 0;
	if (g_glScroll > g_glMaxScroll) g_glScroll = g_glMaxScroll;

	if ((act & SCE_CTRL_TRIANGLE) || ((act & SCE_CTRL_CROSS) && g_glSel == L->nVerses + 5)) {
		char title[96], out[256];
		snprintf(title, sizeof title, "%s: %s", gtr(GT_MY_NOTES), L->title);
		if (osk_input(title, g_guideNotes[g_guideIdx], out, sizeof out)) {
			snprintf(g_guideNotes[g_guideIdx], sizeof g_guideNotes[g_guideIdx], "%s", out);
			save_all();
			guide_lesson_layout(0);
			toast(out[0] ? gtr(GT_NOTE_SAVED) : gtr(GT_NOTE_CLEARED));
		}
		return;
	}
	if ((act & SCE_CTRL_CROSS) && g_glSel < L->nVerses) {
		if (g_prim >= 0) {
			const GuideVerse *v = &L->verses[g_glSel];
			g_activeSess = -1;
			open_chapter(v->b, v->c, v->v1);
		} else {
			message_box(gtr(GT_NO_BIBLE_L1), gtr(GT_NO_BIBLE_L2), 0);
		}
		return;
	}
	if (act & SCE_CTRL_CIRCLE) {
		g_guideSel = g_guideIdx;
		g_screen = S_GUIDE;
	}
}

static void go_home(void);

static void switch_version(int idx)
{
	if (idx < 0 || idx >= g_ninst || idx == g_prim) return;
	g_selActive = 0;
	g_verseBar = 0;
	if (g_cmp == idx) { bible_free(&g_bib[1]); g_cmp = -1; }
	int oldcmp = g_cmp;
	char cmpfile[96] = "";
	if (oldcmp >= 0) snprintf(cmpfile, sizeof cmpfile, "%s", g_inst[oldcmp].file);
	if (!set_primary(idx)) { message_box("Could not open that version.", NULL, 0); return; }
	if (cmpfile[0]) g_cmp = find_installed(cmpfile);
	relayout();
	char m[100];
	snprintf(m, sizeof m, "Version: %s %s", g_bib[0].lang, g_bib[0].ver);
	toast(m);
}

static void open_drop_theme(void)
{
	drop_begin(DROP_THEME, tr(T_THEME), g_theme);
	for (int i = 0; i < NTHEMES; i++) drop_add(THEME_NAMES[i], i);
	drop_finalize();
}

static void open_drop_for_setting(int row)
{
	if (row == 0) {
		drop_begin(DROP_LAYOUT, tr(T_LAYOUT), g_layout);
		for (int i = 0; i < 3; i++) drop_add(LAYOUT_NAMES[i], i);
		drop_finalize();
	} else if (row == 1) {
		drop_begin(DROP_SIZE, tr(T_TEXT_SIZE), g_sizeIdx);
		for (int i = 0; i < NSIZES; i++) { char b[16]; snprintf(b, sizeof b, "%d", i + 1); drop_add(b, i); }
		drop_finalize();
	} else if (row == 2) {
		g_bold = !g_bold; relayout();
	} else if (row == 3) {
		g_night = !g_night;
	}
}

static void open_drop_for_ver(int row)
{
	if (row == 0) {
		if (g_cmp >= 0) { set_compare(-1); relayout(); }
		else {
			if (g_ninst <= 1) { toast("Import another version for parallel mode"); return; }
			for (int i = 0; i < g_ninst; i++) if (i != g_prim) { set_compare(i); relayout(); break; }
		}
	} else if (row == 1) {
		if (g_ninst <= 0) return;
		drop_begin(DROP_VER1, tr(T_VER1), g_prim);
		for (int i = 0; i < g_ninst; i++) {
			char b[96]; snprintf(b, sizeof b, "%s %s", g_inst[i].lang, g_inst[i].ver);
			drop_add(b, i);
		}
		drop_finalize();
	} else if (row == 2 && g_cmp >= 0) {
		if (g_ninst <= 1) return;
		drop_begin(DROP_VER2, tr(T_VER2), g_cmp);
		for (int i = 0; i < g_ninst; i++) if (i != g_prim) {
			char b[96]; snprintf(b, sizeof b, "%s %s", g_inst[i].lang, g_inst[i].ver);
			drop_add(b, i);
		}
		drop_finalize();
	}
}

static void open_drop_applang(void)
{
	drop_begin(DROP_APPLANG, tr(T_APP_LANG), g_appLang);
	for (int i = 0; i < N_APP_LANGS; i++) drop_add(APP_LANG_NAMES[i], i);
	drop_finalize();
}

static int g_dropInst = -1;
static void open_drop_veract(int i)
{
	if (i < 0 || i >= g_ninst) return;
	g_dropInst = i;
	char t[110]; snprintf(t, sizeof t, "%s %s", g_inst[i].lang, g_inst[i].ver);
	drop_begin(DROP_VERACT, t, -1);
	if (i != g_prim) drop_add("Set as Version 1", 0);
	if (i != g_cmp && i != g_prim) drop_add("Set as Version 2", 1);
	drop_add("Delete", 2);
	drop_finalize();
}

static void drop_apply(int tag, int val)
{
	switch (tag) {
	case DROP_LAYOUT: g_layout = val; relayout(); break;
	case DROP_SIZE: g_sizeIdx = val; relayout(); break;
	case DROP_THEME: g_theme = val; break;
	case DROP_VER1:
		if (val != g_prim) {
			if (g_cmp >= 0 && val == g_cmp) {
				int oldPrim = g_prim;
				switch_version(val);
				set_compare(oldPrim);
				relayout();
			} else switch_version(val);
		}
		break;
	case DROP_VER2:
		set_compare(val); relayout(); break;
	case DROP_APPLANG:
		g_appLang = val; break;
	case DROP_VERACT: {
		int i = g_dropInst;
		if (i < 0 || i >= g_ninst) break;
		if (val == 0) drop_apply(DROP_VER1, i);
		else if (val == 1) { set_compare(i); relayout(); }
		else { delete_installed(i); if (g_ninst == 0) enter_setup(1); }
		break; }
	}
}

static int list_touch(int n, int y0, int y1, int rowh, int *top, int *sel);

static void dropdown_input(unsigned down, unsigned rep)
{
	int vis = g_drop.count < 7 ? g_drop.count : 7;
	if (vis < 1) vis = 1;
	int rowh = 44, bw = 420, bh = 114 + vis * rowh;
	int bx = (SCR_W - bw) / 2, by = (SCR_H - bh) / 2;
	int y0 = by + 62, y1 = y0 + vis * rowh;
	int prevSel = g_drop.sel;
	if (rep & SCE_CTRL_UP && g_drop.sel > 0) g_drop.sel--;
	if (rep & SCE_CTRL_DOWN && g_drop.sel < g_drop.count - 1) g_drop.sel++;
	if (g_drop.sel < g_drop.top) g_drop.top = g_drop.sel;
	if (g_drop.sel >= g_drop.top + vis) g_drop.top = g_drop.sel - vis + 1;
	if (g_drop.sel != prevSel && g_drop.sel >= 0 && g_drop.sel < g_drop.count) {
		if (g_drop.tag == DROP_SIZE) {
			g_sizeIdx = g_drop.vals[g_drop.sel];
			g_drop.cur = g_sizeIdx;
			relayout();
		} else if (g_drop.tag == DROP_THEME) {
			g_theme = g_drop.vals[g_drop.sel];
			g_drop.cur = g_theme;
		}
	}
	int act = 0;
	if (g_tStart && (g_tx < bx || g_tx > bx + bw || g_ty < by || g_ty > by + bh)) {
		if (g_drop.tag == DROP_SIZE && g_sizeIdx != g_drop.orig) { g_sizeIdx = g_drop.orig; relayout(); }
		else if (g_drop.tag == DROP_THEME) { g_theme = g_drop.orig; }
		g_drop.active = 0; return;
	}
	if (list_touch(g_drop.count, y0, y1, rowh, &g_drop.top, &g_drop.sel)) act = 1;
	if (down & SCE_CTRL_CROSS) act = 1;
	if (act && g_drop.count > 0) {
		int tag = g_drop.tag, val = g_drop.vals[g_drop.sel];
		g_drop.active = 0;
		drop_apply(tag, val);
		return;
	}
	if (down & SCE_CTRL_CIRCLE) {
		if (g_drop.tag == DROP_SIZE && g_sizeIdx != g_drop.orig) { g_sizeIdx = g_drop.orig; relayout(); }
		else if (g_drop.tag == DROP_THEME) { g_theme = g_drop.orig; }
		g_drop.active = 0;
	}
}

static void draw_dropdown(void)
{
	if (!g_drop.active) return;
	int vis = g_drop.count < 7 ? g_drop.count : 7;
	if (vis < 1) vis = 1;
	int rowh = 44, bw = 420, bh = 114 + vis * rowh;
	int bx = (SCR_W - bw) / 2, by = (SCR_H - bh) / 2;
	int y0 = by + 62;
	vita2d_draw_rectangle(0, 0, SCR_W, SCR_H, RGBA8(0, 0, 0, 125));
	rrect_outline(bx, by, bw, bh, 20, col_border(), col_card());
	char dt[80]; snprintf(dt, sizeof dt, "%s", g_drop.title);
	trunc_fit_b(dt, 1.18f, bw - 44);
	text_b(480 - twidth_b(1.18f, dt) / 2, text_y_center(by + 8, 42, 1.18f), col_fg(), 1.18f, dt);
	vita2d_draw_rectangle(bx + 20, by + 54, bw - 40, 1, col_border());
	int hasSb = (g_drop.count > vis);
	int rowW = hasSb ? (bw - 56) : (bw - 36);
	for (int i = 0; i < vis && g_drop.top + i < g_drop.count; i++) {
		int idx = g_drop.top + i, y = y0 + i * rowh;
		int isSel = (idx == g_drop.sel);
		int isCur = (g_drop.vals[idx] == g_drop.cur);
		if (isSel) rrect(bx + 18, y + 3, rowW, rowh - 6, (rowh - 6) / 2, col_acc());
		int tx0 = bx + 36;
		if (g_drop.tag == DROP_THEME) {
			int ti = g_drop.vals[idx];
			if (ti >= 0 && ti < NTHEMES) {
				const MTheme *t = g_night ? &M_DARK[ti] : &M_LIGHT[ti];
				rrect(bx + 32, y + rowh / 2 - 9, 18, 18, 9, isSel ? col_on_acc() : col_border());
				rrect(bx + 34, y + rowh / 2 - 7, 14, 14, 7, t->acc);
				rrect(bx + 38, y + rowh / 2 - 3, 6, 6, 3, t->pri);
				tx0 = bx + 60;
			}
		}
		char tmp[96]; snprintf(tmp, sizeof tmp, "%s", g_drop.items[idx]);
		trunc_fit_b(tmp, 0.98f, rowW - (tx0 - (bx + 18)) - (isCur ? 38 : 20));
		text_b(tx0, text_y_center(y + 3, rowh - 6, 0.98f), isSel ? col_on_acc() : (isCur ? col_acc() : col_fg()), 0.98f, tmp);
		if (isCur) {
			int cx = bx + 18 + rowW - 22, cy = y + rowh / 2 - 6;
			rrect(cx, cy, 12, 12, 6, isSel ? col_on_acc() : col_acc());
			rrect(cx + 3, cy + 3, 6, 6, 3, isSel ? col_acc() : col_card());
		}
	}
	if (hasSb) {
		int trackH = vis * rowh - 12, barH = (trackH * vis) / g_drop.count;
		if (barH < 22) barH = 22;
		int maxTop = g_drop.count - vis, barY = y0 + 6 + (maxTop > 0 ? ((trackH - barH) * g_drop.top) / maxTop : 0);
		rrect(bx + bw - 24, y0 + 6, 6, trackH, 3, col_surf());
		rrect(bx + bw - 24, barY, 6, barH, 3, col_dim());
	}
	vita2d_draw_rectangle(bx + 20, by + bh - 44, bw - 40, 1, col_border());
	char fht[120];
	snprintf(fht, sizeof fht, "{O} %s    {D} Navigate    {X} Select", tr(T_CANCEL));
	draw_hint(480 - hint_width(0.8f, fht) / 2, text_y_center(by + bh - 42, 40, 0.8f), col_dim(), 0.8f, fht);
}

static void reader_input(unsigned down, unsigned rep, unsigned held, const SceCtrlData *pad)
{
	static int tstate, thandle, tmoved, tframes, sx, sy, lx, ly, longWord = -1;
	if (g_animActive) {
		unsigned int flipBtns = SCE_CTRL_LEFT | SCE_CTRL_RIGHT | SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER | SCE_CTRL_UP | SCE_CTRL_DOWN;
		if (g_animT >= 8 && ((down & flipBtns) || g_tStart)) {
			anim_finish_now();
		} else {
			tstate = 0; return;
		}
	}

	if (g_ui == 1) {
		if (rep & SCE_CTRL_UP && g_setSel > 0) g_setSel--;
		if (rep & SCE_CTRL_DOWN && g_setSel < 4) g_setSel++;
		if (down & SCE_CTRL_CROSS) { if (g_setSel == 4) sess_save_current(); else open_drop_for_setting(g_setSel); }
		if ((rep & (SCE_CTRL_LEFT | SCE_CTRL_RIGHT)) && (g_setSel == 2 || g_setSel == 3)) open_drop_for_setting(g_setSel);
		if (down & (SCE_CTRL_CIRCLE | SCE_CTRL_START)) g_ui = 0;
		if (g_tStart) {
			int row = (g_ty - 163) / 54;
			if (g_ty < 99 || g_ty > 499 || g_tx < 230 || g_tx > 730) g_ui = 0;
			else if (row >= 0 && row < 5 && g_ty - 163 - row * 54 < 46) { g_setSel = row; if (row == 4) sess_save_current(); else open_drop_for_setting(row); }
		}
		return;
	}
	if (g_ui == 2) {
		int rows = (g_cmp >= 0) ? 3 : 2;
		if (g_popSel >= rows) g_popSel = rows - 1;
		if (rep & SCE_CTRL_UP && g_popSel > 0) g_popSel--;
		if (rep & SCE_CTRL_DOWN && g_popSel < rows - 1) g_popSel++;
		if (down & SCE_CTRL_CROSS) open_drop_for_ver(g_popSel);
		if ((rep & (SCE_CTRL_LEFT | SCE_CTRL_RIGHT)) && g_popSel == 0) open_drop_for_ver(0);
		if (down & (SCE_CTRL_CIRCLE | SCE_CTRL_SQUARE)) g_ui = 0;
		if (g_tStart) {
			int bh = 128 + rows * 56, by = (SCR_H - bh) / 2;
			int row = (g_ty - (by + 68)) / 56;
			if (g_tx < 210 || g_tx > 750 || g_ty < by || g_ty > by + bh) g_ui = 0;
			else if (row >= 0 && row < rows && g_ty - (by + 68) - row * 56 < 48) { g_popSel = row; open_drop_for_ver(row); }
		}
		return;
	}

	if (g_selActive) {
		if (down & SCE_CTRL_TRIANGLE) sel_note();
		else if (down & SCE_CTRL_SQUARE) sel_highlight();
		else if (down & SCE_CTRL_CIRCLE) g_selActive = 0;
	} else {
		if (down & SCE_CTRL_START) { g_verseBar = 0; g_ui = 1; return; }
		if (g_verseBar) {
			if (down & SCE_CTRL_CIRCLE) { g_verseBar = 0; return; }
			if (down & SCE_CTRL_TRIANGLE) { toggle_mark('H', g_book, g_chap, g_cur); toast(hl_col(g_book, g_chap, g_cur) ? "Verse highlighted (press again to change colour)" : "Highlight removed"); }
			else if (down & SCE_CTRL_SQUARE) { g_verseBar = 0; note_verse(g_cur); return; }
			else if (down & SCE_CTRL_CROSS) { toggle_mark('B', g_book, g_chap, g_cur); toast(is_mark('B', g_book, g_chap, g_cur) ? "Verse bookmarked" : "Bookmark removed"); }
		} else {
			if (down & SCE_CTRL_CIRCLE) { if (g_activeSess >= 0) { sess_sync_active(); g_activeSess = -1; save_all(); } g_sel = g_book - 1; g_top = 0; g_screen = S_BOOKS; return; }
			if (down & SCE_CTRL_SQUARE) { g_ui = 2; }
			if (down & SCE_CTRL_CROSS) { g_verseBar = 1; }
			if (down & SCE_CTRL_TRIANGLE) { toggle_mark('H', g_book, g_chap, g_cur); toast(hl_col(g_book, g_chap, g_cur) ? "Verse highlighted (press again to change colour)" : "Highlight removed"); }
			if (down & SCE_CTRL_RTRIGGER) begin_chap_flip(1);
			if (down & SCE_CTRL_LTRIGGER) begin_chap_flip(-1);
		}
		if (rep & SCE_CTRL_DOWN) { move_verse(1); g_verseBar = 0; }
		if (rep & SCE_CTRL_UP) { move_verse(-1); g_verseBar = 0; }
		if (g_layout == 0) {
			int ay = (int)pad->ry - 128;
			if (ay > 24 || ay < -24) { g_scroll += ay / 5.0f; g_verseBar = 0; }
			if (rep & SCE_CTRL_RIGHT) { g_verseBar = 0; g_scroll += view_h() - line_h(); }
			if (rep & SCE_CTRL_LEFT) { g_verseBar = 0; g_scroll -= view_h() - line_h(); }
			clamp_scroll();
		} else {
			int pd = (down & SCE_CTRL_RIGHT) ? 1 : (down & SCE_CTRL_LEFT) ? -1 : 0;
			if (pd && g_layout == 2) {

				int side = verse_side(g_cur);
				g_verseBar = 0;
				if (side < 0) g_cur = page_first_verse(g_page);
				else if ((pd > 0 && side == 0) || (pd < 0 && side == 1)) {
					int v = verse_on_other_page(side, !side);
					if (v) g_cur = v;
					else if (col_owner(!side) && cross_to_col(!side, cur_row_on(g_page + side))) {  }
					else begin_flip(pd);
				} else begin_flip(pd);
			} else if (pd) begin_flip(pd);
		}
	}
	if (g_screen != S_READ || g_ui) return;

	if (g_tStart) {
		sx = lx = g_tx; sy = ly = g_ty; tframes = 0; tmoved = 0; tstate = 1; thandle = -1; longWord = -1; g_swipeVel = 0.0f;
		if (g_ty < HEADER_H) {
			char bp[80], vp[120];
			ReaderHdr h;
			get_reader_hdr(&h, bp, sizeof bp, vp, sizeof vp);
			if (g_tx >= h.bx && g_tx < h.bx + h.bw) { if (g_activeSess >= 0) { sess_sync_active(); g_activeSess = -1; save_all(); } g_verseBar = 0; g_sel = g_book - 1; g_top = 0; g_screen = S_BOOKS; tstate = 0; return; }
			if (g_tx >= h.vx && g_tx < h.vx + h.vw) { g_verseBar = 0; g_ui = 2; tstate = 0; return; }
			if (g_tx >= h.aax && g_tx < h.aax + h.aaw) { g_verseBar = 0; g_ui = 1; g_setSel = 1; tstate = 0; return; }
			if (g_tx >= h.bkx && g_tx < h.bkx + h.bkw) {
				toggle_mark('B', g_book, g_chap, g_cur);
				toast(is_mark('B', g_book, g_chap, g_cur) ? "Verse bookmarked" : "Bookmark removed");
				tstate = 0; return;
			}
			if (g_tx >= h.hmx && g_tx < h.hmx + h.hmw) { go_home(); tstate = 0; return; }
		}
		if (g_verseBar && !g_selActive) {
			int fx, fy, fw, fh, bx[3], bw[3];
			if (verse_bar_layout(&fx, &fy, &fw, &fh, bx, bw) &&
				g_tx >= fx - 4 && g_tx <= fx + fw + 4 && g_ty >= fy - 4 && g_ty <= fy + fh + 4) {
				int hit = -1;
				for (int i = 0; i < 3; i++)
					if (g_tx >= bx[i] - 3 && g_tx <= bx[i] + bw[i] + 3) { hit = i; break; }
				tstate = 0;
				if (hit == 0) {
					toggle_mark('H', g_book, g_chap, g_cur);
					toast(hl_col(g_book, g_chap, g_cur) ? "Verse highlighted (press again to change colour)" : "Highlight removed");
				} else if (hit == 1) { g_verseBar = 0; note_verse(g_cur); }
				else if (hit == 2) {
					toggle_mark('B', g_book, g_chap, g_cur);
					toast(is_mark('B', g_book, g_chap, g_cur) ? "Verse bookmarked" : "Bookmark removed");
				}
				return;
			}
		}
		if (g_selActive && g_selA < g_nwords && g_selB < g_nwords) {
			if (g_ty > SCR_H - FOOTER_H - 36 && g_ty < SCR_H - FOOTER_H) {
				int bx = 24, hit = -1;
				static const char *tb[3] = {"{O} Cancel", "{S} Highlight", "{T} Note"};
				for (int i = 0; i < 3; i++) { int w = hint_width(0.84f, tb[i]) + 24; if (g_tx >= bx && g_tx < bx + w) hit = i; bx += w + 10; }
				tstate = 0;
				if (hit == 2) sel_note(); else if (hit == 1) sel_highlight(); else if (hit == 0) g_selActive = 0;
				return;
			}
			for (int h = 0; h < 2; h++) {
				int hx, hy;
				if (handle_pos(h, &hx, &hy) && abs(g_tx - hx) < 32 && abs(g_ty - (hy + 2)) < 32) { thandle = h; tstate = 4; int lo, hi; sel_norm(&lo, &hi); g_selA = lo; g_selB = hi; }
			}
		}
		if (g_layout && !g_selActive && tstate == 1 && g_ty >= 496 && g_ty <= 544) {
			if (g_tx <= 14 + reader_ew()) { g_night = !g_night; tstate = 0; return; }
			if (g_tx <= 14 + reader_ew() + 8 + 102 + 6) { begin_flip(-1); tstate = 0; return; }
			if (g_tx >= SCR_W - 122) { begin_flip(1); tstate = 0; return; }
		}
	} else if (g_tNow && tstate) {
		int dx = g_tx - lx, dy = g_ty - ly;
		tframes++;
		if (abs(g_tx - sx) > 12 || abs(g_ty - sy) > 12) tmoved = 1;
		if (tstate == 1) {
			if (tmoved) { tstate = 2; g_verseBar = 0; }
			else if (tframes == 24) {
				claim_col_at(sx, sy);
				int v = hit_verse(sx, sy);
				longWord = hit_word(sx, sy);
				if (v > 0) { g_cur = v; g_verseBar = 1; g_selActive = 0; tstate = 5; }
				else if (longWord >= 0) { g_verseBar = 0; g_selActive = 1; g_selA = g_selB = longWord; tstate = 3; }
			}
		}
		if (tstate == 2) {
			if (g_layout == 0) { g_scroll -= dy; clamp_scroll(); }
			else if (abs(g_tx - sx) > abs(g_ty - sy) || g_dragX != 0) {
				g_dragX += dx;
				g_swipeVel = g_swipeVel * 0.55f + (float)dx * 0.45f;
				float sp = flip_span();
				if (g_dragX > sp) g_dragX = sp;
				if (g_dragX < -sp) g_dragX = -sp;
			}
		} else if (tstate == 5) {
			if ((abs(g_tx - sx) > 14 || abs(g_ty - sy) > 14) && longWord >= 0) {
				g_verseBar = 0; g_selActive = 1; g_selA = longWord;
				int w = hit_word(g_tx, g_ty - 6);
				g_selB = w >= 0 ? w : longWord;
				tstate = 3;
			}
		} else if (tstate == 3) {
			int w = hit_word(g_tx, g_ty - 6);
			if (w >= 0) g_selB = w;
		} else if (tstate == 4) {
			int w = hit_word(g_tx, g_ty - 28);
			if (w >= 0) {
				if (thandle == 0) g_selA = w; else g_selB = w;
				if (g_selA > g_selB) { int t = g_selA; g_selA = g_selB; g_selB = t; thandle = !thandle; }
			}
		}
		lx = g_tx; ly = g_ty;
	} else if (g_tRel && tstate) {
		if (tstate == 1 && !tmoved && tframes < 24) {
			if (g_selActive) g_selActive = 0;
			else {
				claim_col_at(sx, sy);
				int v = hit_verse(sx, sy);
				if (v > 0) g_cur = v;
				g_verseBar = 0;
			}
		} else if (tstate == 2 && g_layout) {
			int dir = g_dragX < 0 ? 1 : -1;
			float sp = flip_span();
			float v = fabsf(g_swipeVel);
			int flickCommit = (v > 10.0f && fabsf(g_dragX) > 22.0f && ((g_swipeVel < 0 && dir > 0) || (g_swipeVel > 0 && dir < 0)));
			if (fabsf(g_dragX) > 100.0f || flickCommit) {
				float rem = fabsf(-dir * sp - g_dragX);
				float effV = v < 12.0f ? 12.0f : v;
				int fr = (int)(rem / (effV * 0.72f) + 10.0f);
				start_anim_ex(g_dragX, -dir * sp, dir, 1, fr);
			} else {
				int fr = (int)(fabsf(g_dragX) / 14.0f + 10.0f);
				start_anim_ex(g_dragX, 0.0f, dir, 0, fr);
			}
			g_swipeVel = 0.0f;
		}
		tstate = 0;
	}
}

static int list_touch(int n, int y0, int y1, int rowh, int *top, int *sel)
{
	static int lt_state, lt_sy, lt_ly, lt_acc, lt_moved;
	int vis = (y1 - y0) / rowh; if (vis < 1) vis = 1;
	int maxTop = n > vis ? n - vis : 0;
	if (*top > maxTop) *top = maxTop;
	if (*top < 0) *top = 0;
	if (g_tStart) {
		if (g_ty >= y0 && g_ty < y1) { lt_state = 1; lt_sy = lt_ly = g_ty; lt_acc = 0; lt_moved = 0; }
		else lt_state = 0;
	} else if (g_tNow && lt_state) {
		int dy = g_ty - lt_ly; lt_ly = g_ty;
		if (abs(g_ty - lt_sy) > 10) lt_moved = 1;
		if (lt_moved) {
			lt_acc -= dy;
			while (lt_acc >= rowh) { if (*top < maxTop) (*top)++; lt_acc -= rowh; }
			while (lt_acc <= -rowh) { if (*top > 0) (*top)--; lt_acc += rowh; }
		}
	} else if (g_tRel && lt_state) {
		lt_state = 0;
		if (!lt_moved && n > 0) {
			int idx = *top + (lt_sy - y0) / rowh;
			if (idx >= 0 && idx < n) { *sel = idx; return 1; }
		}
	}
	return 0;
}

// ---- Main
static int screen_item_count(void)
{
	switch (g_screen) {
	case S_HOME: return g_nhome;
	case S_BOOKS: return nbk();
	case S_CHAPTERS: return g_bib[0].nCh[g_book];
	case S_LANG: return g_nlangs + LANG_OFF();
	case S_VER: return g_nv;
	case S_LIST: return g_listKind <= LK_CMP ? g_ninst : g_nrows;
	case S_SETTINGS: return 3;
	case S_SETUP: return 2;
	case S_DISCOVER: return g_nrepos;
	case S_LOCAL: return g_nlocal;
	default: return 0;
	}
}

int main(void)
{
	sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
	sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);
	vita2d_init_advanced(4 * 1024 * 1024);
	vita2d_set_clear_color(0xFF000000);
	sysfont_init();
	font_init();
	btn_icons_init();
	ui_icons_init();
	for (int i = 0; i < 256; i++) snprintf(g_supStr[i], sizeof g_supStr[i], "%d", i);
	set_clocks(0);

	load_sources();
	scan_installed();
	load_all();
	if (g_prim < 0) {
		if (!g_nsrc) message_box("versions.txt is missing from the app.", "Reinstall the VPK.", 0);
		enter_setup(0);
	} else {
		wrap_chapter();
		if (g_cur < 1) g_cur = 1;
		g_screen = S_HOME;
	}

	SceCtrlData pad;
	unsigned int prevBtns = 0;
	int holdFrames = 0, running = 1;
	while (running) {
		sceCtrlPeekBufferPositive(0, &pad, 1);
		unsigned int btns = pad.buttons;
		if (pad.lx < 64) btns |= SCE_CTRL_LEFT;
		else if (pad.lx > 192) btns |= SCE_CTRL_RIGHT;
		if (pad.ly < 64) btns |= SCE_CTRL_UP;
		else if (pad.ly > 192) btns |= SCE_CTRL_DOWN;
		if (g_flushInput) { prevBtns = btns; g_flushInput = 0; }
		unsigned int down = btns & ~prevBtns, held = btns;
		prevBtns = btns;
		unsigned int rep = down;
		if (held & (SCE_CTRL_UP | SCE_CTRL_DOWN | SCE_CTRL_LEFT | SCE_CTRL_RIGHT)) {
			holdFrames++;
			if (holdFrames > 18 && holdFrames % 3 == 0) rep |= held;
		} else holdFrames = 0;

		if ((down & SCE_CTRL_SELECT) && (g_screen == S_HOME || g_screen == S_READ || g_screen == S_SETUP)) {
			g_night = !g_night;
			if (g_screen == S_READ) toast(g_night ? "Dark mode" : "Light mode");
		}
		{
			SceTouchData td0;
			sceTouchPeek(SCE_TOUCH_PORT_FRONT, &td0, 1);
			static int tprev;
			int tn = td0.reportNum > 0;
			g_tStart = tn && !tprev; g_tRel = !tn && tprev; g_tNow = tn;
			if (tn) { g_tx = td0.report[0].x / 2; g_ty = td0.report[0].y / 2; }
			tprev = tn;
		}
		if (g_screen == S_READ) { anim_step(); if (g_toastT > 0) g_toastT--; }

		int n = screen_item_count();
		if (g_screen != S_READ && n > 0 && g_sel >= n) g_sel = n - 1;
		{

			static int visScr = -1;
			if (g_screen != visScr) {
				visScr = g_screen;
				if (n > 0 && g_screen != S_READ && g_screen != S_HOME && g_screen != S_SETTINGS && g_screen != S_SETUP && g_screen != S_CHAPTERS && g_screen != S_GUIDE && g_screen != S_GUIDE_LESSON) {
					int gy0 = (g_screen == S_DISCOVER) ? 162 : (g_screen == S_LANG ? 128 : ((g_screen == S_VER || g_screen == S_LOCAL) ? 62 : 60));
					int gy1 = (g_screen == S_DISCOVER) ? 452 : ((g_screen == S_VER || g_screen == S_LOCAL) ? 446 : 468);
					int grh = (g_screen == S_DISCOVER) ? 58 : ((g_screen == S_VER || g_screen == S_LOCAL) ? 56 : 44);
					int gvis = (gy1 - gy0) / grh; if (gvis < 1) gvis = 1;
					if (g_sel < g_top || g_sel >= g_top + gvis) g_top = g_sel - gvis / 2;
					if (g_top > n - gvis) g_top = n - gvis;
					if (g_top < 0) g_top = 0;
				}
			}
		}
		if (!g_drop.active && g_screen != S_READ && g_screen != S_HOME && g_screen != S_SETTINGS && g_screen != S_SETUP && g_screen != S_CARDS && g_screen != S_GUIDE && g_screen != S_GUIDE_LESSON) {
			int movedKey = 0;
			if (g_screen == S_CHAPTERS) {
				if (rep & SCE_CTRL_LEFT && g_sel > 0) { g_sel--; movedKey = 1; }
				if (rep & SCE_CTRL_RIGHT && g_sel < n - 1) { g_sel++; movedKey = 1; }
				if (rep & SCE_CTRL_UP && g_sel >= 10) { g_sel -= 10; movedKey = 1; }
				if (rep & SCE_CTRL_DOWN && g_sel + 10 < n) { g_sel += 10; movedKey = 1; }
			} else {
				if (rep & SCE_CTRL_UP && g_sel > 0) { g_sel--; movedKey = 1; }
				if (rep & SCE_CTRL_DOWN && g_sel < n - 1) { g_sel++; movedKey = 1; }
				if (rep & SCE_CTRL_LEFT) { g_sel = g_sel > 8 ? g_sel - 8 : 0; movedKey = 1; }
				if (rep & SCE_CTRL_RIGHT) { g_sel = g_sel + 8 < n ? g_sel + 8 : (n ? n - 1 : 0); movedKey = 1; }
			}
			if (movedKey && g_screen != S_CHAPTERS) {
				int y0 = (g_screen == S_DISCOVER) ? 162 : (g_screen == S_LANG ? 128 : (g_screen == S_HOME ? 238 : ((g_screen == S_VER || g_screen == S_LOCAL) ? 62 : 60)));
				int y1 = (g_screen == S_DISCOVER) ? 452 : (g_screen == S_HOME ? 478 : ((g_screen == S_VER || g_screen == S_LOCAL) ? 446 : 468));
				int rh = (g_screen == S_DISCOVER) ? 58 : (g_screen == S_HOME ? 40 : ((g_screen == S_VER || g_screen == S_LOCAL) ? 56 : 44));
				int vis = (y1 - y0) / rh; if (vis < 1) vis = 1;
				if (g_sel < g_top) g_top = g_sel;
				if (g_sel >= g_top + vis) g_top = g_sel - vis + 1;
			}
		}

		unsigned int act = down;
		if (g_drop.active) {
			dropdown_input(down, rep);
		} else switch (g_screen) {
		case S_HOME: {
			if (g_votdPop && g_prim >= 0) {
				if (down & SCE_CTRL_CIRCLE) { g_votdPop = 0; break; }
				int openV = (down & SCE_CTRL_CROSS) ? 1 : 0;
				if (g_tStart) {
					int bx = 44, by = 34, bw = SCR_W - 88, bh = SCR_H - 68;
					if (g_tx < bx || g_tx > bx + bw || g_ty < by || g_ty > by + bh) { g_votdPop = 0; break; }
					if (g_ty >= by + bh - 60) {
						if (g_tx < bx + 220) { g_votdPop = 0; break; }
						if (g_tx > bx + bw - 280) openV = 1;
					}
				}
				if (openV) {
					g_votdPop = 0;
					SceDateTime dt; sceRtcGetCurrentClockLocalTime(&dt);
					const short *vr = VOTD[(dt.month * 31 + dt.day) % NVOTD];
					g_activeSess = -1;
					open_chapter(vr[0], vr[1], vr[2]);
				}
				break;
			}
			if (g_ui == 2) {
				int rows = (g_cmp >= 0) ? 3 : 2;
				if (g_popSel >= rows) g_popSel = rows - 1;
				if (rep & SCE_CTRL_UP && g_popSel > 0) g_popSel--;
				if (rep & SCE_CTRL_DOWN && g_popSel < rows - 1) g_popSel++;
				if (down & SCE_CTRL_CROSS) open_drop_for_ver(g_popSel);
				if ((rep & (SCE_CTRL_LEFT | SCE_CTRL_RIGHT)) && g_popSel == 0) open_drop_for_ver(0);
				if (down & (SCE_CTRL_CIRCLE | SCE_CTRL_SQUARE)) g_ui = 0;
				if (g_tStart) {
					int bh = 128 + rows * 56, by = (SCR_H - bh) / 2;
					int row = (g_ty - (by + 68)) / 56;
					if (g_tx < 210 || g_tx > 750 || g_ty < by || g_ty > by + bh) g_ui = 0;
					else if (row >= 0 && row < rows && g_ty - (by + 68) - row * 56 < 48) { g_popSel = row; open_drop_for_ver(row); }
				}
				break;
			}

			if (rep & SCE_CTRL_UP) {
				switch (g_homeFocus) {
				case HF_VOTD: g_homeFocus = HF_SEARCH; break;
				case HF_PLAN: case HF_BOOKMARKS: g_homeFocus = HF_VOTD; break;
				case HF_NOTES: g_homeFocus = HF_PLAN; break;
				case HF_HIGHLIGHTS: g_homeFocus = HF_BOOKMARKS; break;
				case HF_ACT0: g_homeFocus = HF_VER; break;
				case HF_ACT1: g_homeFocus = HF_ACT0; break;
				case HF_ACT2: g_homeFocus = HF_ACT1; break;
				case HF_ACT3: g_homeFocus = HF_ACT2; break;
				case HF_ACT4: g_homeFocus = HF_ACT3; break;
				case HF_ACT5: g_homeFocus = HF_ACT4; break;
				}
			}
			if (rep & SCE_CTRL_DOWN) {
				switch (g_homeFocus) {
				case HF_SEARCH: g_homeFocus = HF_VOTD; break;
				case HF_VER: g_homeFocus = HF_ACT0; break;
				case HF_VOTD: g_homeFocus = HF_PLAN; break;
				case HF_PLAN: g_homeFocus = HF_NOTES; break;
				case HF_BOOKMARKS: g_homeFocus = HF_HIGHLIGHTS; break;
				case HF_ACT0: g_homeFocus = HF_ACT1; break;
				case HF_ACT1: g_homeFocus = HF_ACT2; break;
				case HF_ACT2: g_homeFocus = HF_ACT3; break;
				case HF_ACT3: g_homeFocus = HF_ACT4; break;
				case HF_ACT4: g_homeFocus = HF_ACT5; break;
				}
			}
			if (rep & SCE_CTRL_LEFT) {
				switch (g_homeFocus) {
				case HF_VER: g_homeFocus = HF_SEARCH; break;
				case HF_BOOKMARKS: g_homeFocus = HF_PLAN; break;
				case HF_HIGHLIGHTS: g_homeFocus = HF_NOTES; break;
				case HF_ACT0: case HF_ACT1: g_homeFocus = HF_VOTD; break;
				case HF_ACT2: case HF_ACT3: g_homeFocus = HF_BOOKMARKS; break;
				case HF_ACT4: case HF_ACT5: g_homeFocus = HF_HIGHLIGHTS; break;
				}
			}
			if (rep & SCE_CTRL_RIGHT) {
				switch (g_homeFocus) {
				case HF_SEARCH: g_homeFocus = HF_VER; break;
				case HF_VOTD: g_homeFocus = HF_ACT0; break;
				case HF_PLAN: g_homeFocus = HF_BOOKMARKS; break;
				case HF_NOTES: g_homeFocus = HF_HIGHLIGHTS; break;
				case HF_BOOKMARKS: g_homeFocus = HF_ACT2; break;
				case HF_HIGHLIGHTS: g_homeFocus = HF_ACT4; break;
				}
			}
			if (g_tStart) {
				if (g_ty < 52 && g_tx >= 325 && g_tx <= 635) { g_homeFocus = HF_SEARCH; act |= SCE_CTRL_CROSS; }
				else if (g_ty < 52 && g_tx > 680) { g_homeFocus = HF_VER; act |= SCE_CTRL_CROSS; }
				else if (g_ty >= 60 && g_ty <= 194 && g_tx >= 24 && g_tx <= 468) { g_homeFocus = HF_VOTD; act |= SCE_CTRL_CROSS; }
				else if (g_ty >= 234 && g_ty <= 346 && g_tx >= 24 && g_tx <= 238) { g_homeFocus = HF_PLAN; act |= SCE_CTRL_CROSS; }
				else if (g_ty >= 234 && g_ty <= 346 && g_tx >= 254 && g_tx <= 468) { g_homeFocus = HF_BOOKMARKS; act |= SCE_CTRL_CROSS; }
				else if (g_ty >= 360 && g_ty <= 472 && g_tx >= 24 && g_tx <= 238) { g_homeFocus = HF_NOTES; act |= SCE_CTRL_CROSS; }
				else if (g_ty >= 360 && g_ty <= 472 && g_tx >= 254 && g_tx <= 468) { g_homeFocus = HF_HIGHLIGHTS; act |= SCE_CTRL_CROSS; }
				else if (g_tx >= 496 && g_tx <= 936 && g_ty >= 66 && g_ty < 66 + 6 * 70) {
					int ai = (g_ty - 66) / 70;
					if (ai >= 0 && ai < 6) { g_homeFocus = HF_ACT0 + ai; act |= SCE_CTRL_CROSS; }
				} else if (g_ty >= 494) {
					char ob[48], dm[48], sb[48];
					home_hint_labels(ob, dm, sb);
					int dw = hint_width(0.88f, dm) + 24;
					int sw = hint_width(0.88f, sb) + 24;
					int ow = hint_width(0.88f, ob) + 24;
					int ox = SCR_W - 18 - ow;
					int sx = ox - 10 - sw;
					if (g_tx < 18 + dw + 6) g_night = !g_night;
					else if (g_tx >= ox - 4) act |= SCE_CTRL_CROSS;
					else if (g_homeFocus != HF_SEARCH && g_tx >= sx - 4) do_search();
				}
			}
			if (act & SCE_CTRL_CROSS) {
				switch (g_homeFocus) {
				case HF_SEARCH:
					if (g_prim >= 0) do_search();
					else message_box("No Bible installed yet.", "Download a Bible or import local files first.", 0);
					break;
				case HF_VER: snprintf(g_msg, sizeof g_msg, "%s", tr(T_INSTALLED_VER)); open_list(LK_VERSIONS); break;
				case HF_VOTD:
					if (g_prim >= 0) g_votdPop = 1;
					else enter_setup(1);
					break;
				case HF_PLAN:
					g_screen = S_GUIDE;
					break;
				case HF_BOOKMARKS: open_cards(0); break;
				case HF_NOTES: open_cards(2); break;
				case HF_HIGHLIGHTS: open_cards(1); break;
				case HF_ACT0:
					if (g_prim >= 0) open_sessions();
					else enter_setup(1);
					break;
				case HF_ACT1:
					if (g_prim >= 0) { g_sel = g_book - 1; g_top = 0; g_screen = S_BOOKS; }
					else message_box("No Bible installed yet.", "Download a Bible or import local files first.", 0);
					break;
				case HF_ACT2:
					snprintf(g_msg, sizeof g_msg, "%s", tr(T_INSTALLED_VER)); open_list(LK_VERSIONS);
					break;
				case HF_ACT3: enter_picker(); break;
				case HF_ACT4: nav_to_screen(S_SETTINGS, 0); break;
				case HF_ACT5: running = 0; break;
				}
			}
			if (down & SCE_CTRL_TRIANGLE) {
				if (g_prim >= 0) do_search();
				else message_box("No Bible installed yet.", "Download a Bible or import local files first.", 0);
			}
			break; }
		case S_BOOKS:
			if (list_touch(nbk(), 60, 468, 44, &g_top, &g_sel)) act |= SCE_CTRL_CROSS;
			else if (g_tStart) {
				if (g_ty >= 494 && g_tx < 160) act |= SCE_CTRL_CIRCLE;
			}
			if (act & SCE_CTRL_CROSS) {
				int b = g_sel + 1;
				if (g_bib[0].nCh[b] == 0) message_box("This version has no such book.", NULL, 0);
				else { save_screen_pos(S_BOOKS); int ob = g_book; g_book = b; g_sel = (b == ob && g_chap >= 1 && g_chap <= g_bib[0].nCh[b]) ? g_chap - 1 : 0; g_top = 0; g_screen = S_CHAPTERS; }
			}
			if (act & SCE_CTRL_CIRCLE) go_home();
			break;
		case S_CHAPTERS:
			if (g_tStart) {
				if (g_ty >= 494) {
					if (g_tx < 160) act |= SCE_CTRL_CIRCLE;
				} else {
					int cols = 10, cw = 88, ch = 74, x0 = 40, y0 = 64, rows = 5;
					int top = (g_sel / cols) >= rows ? g_sel / cols - rows + 1 : 0;
					int col = (g_tx - x0) / cw, row = (g_ty - y0) / ch;
					if (col >= 0 && col < cols && row >= 0 && row < rows) {
						int idx = (top + row) * cols + col;
						if (idx >= 0 && idx < n) { g_sel = idx; act |= SCE_CTRL_CROSS; }
					}
				}
			}
			if (act & SCE_CTRL_CROSS) { g_activeSess = -1; open_chapter(g_book, g_sel + 1, 1); }
			if (act & SCE_CTRL_CIRCLE) {
				save_screen_pos(S_CHAPTERS);
				g_prevScreen = S_CHAPTERS;
				g_screen = S_BOOKS;
				g_sel = g_book - 1;
				if (g_scrInit[S_BOOKS]) g_top = g_scrTop[S_BOOKS]; else g_top = 0;
			}
			break;
		case S_SETUP: {
			const char *lbS = g_setupHasBack ? "{M} Continue to App" : (g_setupFromHome ? "{O} Back" : "{O} Skip");
			int lwS = hint_width(0.86f, lbS) + 24;
			int dwS = hint_width(0.86f, g_night ? "{E} Light Mode" : "{E} Dark Mode") + 24;
			if (rep & SCE_CTRL_UP && g_setupSel > 0) g_setupSel--;
			if (rep & SCE_CTRL_DOWN && g_setupSel < 1) g_setupSel++;
			if (g_tStart) {
				if (g_tx >= 150 && g_tx <= 810 && g_ty >= 206 && g_ty <= 294) { g_setupSel = 0; act |= SCE_CTRL_CROSS; }
				else if (g_tx >= 150 && g_tx <= 810 && g_ty >= 312 && g_ty <= 400) { g_setupSel = 1; act |= SCE_CTRL_CROSS; }
				else if (g_ty >= 494 && g_tx >= SCR_W - 18 - dwS - 6) g_night = !g_night;
				else if (g_ty >= 494 && g_tx < 18 + lwS + 6) act |= g_setupHasBack ? SCE_CTRL_START : SCE_CTRL_CIRCLE;
			}
			if (act & SCE_CTRL_CROSS) {
				if (g_setupSel == 0) { scan_local_candidates(); nav_to_screen(S_LOCAL, 0); }
				else enter_picker();
			}
			if (act & (SCE_CTRL_CIRCLE | SCE_CTRL_START)) go_home();
			break; }
		case S_LOCAL:
			if (list_touch(n, 62, 446, 56, &g_top, &g_sel)) act |= SCE_CTRL_CROSS;
			else if (g_tStart) {
				if (g_ty >= 494 && g_tx < 160) act |= SCE_CTRL_CIRCLE;
				else if (g_ty >= 494 && g_tx > SCR_W - 280) act |= SCE_CTRL_START;
			}
			if (act & SCE_CTRL_CROSS && n) g_local[g_sel].sel = !g_local[g_sel].sel;
			if (act & SCE_CTRL_SQUARE) { scan_local_candidates(); g_sel = g_top = 0; }
			if ((act & SCE_CTRL_START) && count_local_sel() > 0) import_local_selected();
			if (act & SCE_CTRL_CIRCLE) {
				save_screen_pos(S_LOCAL);
				if (SETUP_BACK()) { g_prevScreen = S_LOCAL; g_screen = S_SETUP; }
				else if (g_prevScreen == S_LANG) nav_to_screen(S_LANG, 0);
				else if (g_prim >= 0 && g_prevScreen == S_LIST) { snprintf(g_msg, sizeof g_msg, "%s", tr(T_INSTALLED_VER)); open_list(LK_VERSIONS); }
				else go_home();
			}
			break;
		case S_LANG:
			if (list_touch(n, 128, 468, 44, &g_top, &g_sel)) act |= SCE_CTRL_CROSS;
			else if (g_tStart) {
				if (g_filter[0] && g_ty < HEADER_H && g_tx > SCR_W - 200) act |= SCE_CTRL_TRIANGLE;
				else if (g_ty >= 58 && g_ty <= 118 && g_tx >= 30 && g_tx <= SCR_W - 30) act |= SCE_CTRL_SQUARE;
				else if (g_ty >= 494 && g_tx < 160) act |= SCE_CTRL_CIRCLE;
				else if (g_ty >= 494 && g_tx > SCR_W - 280) act |= SCE_CTRL_START;
			}
			if (act & SCE_CTRL_CROSS && n) {
				if (g_sel < LANG_OFF()) { scan_local_candidates(); nav_to_screen(S_LOCAL, 1); }
				else {
					int li = g_sel - LANG_OFF();
					if (li >= 0 && li < g_nlangs) {
						g_curLang = li == 0 ? -1 : li;
						snprintf(g_curLangName, sizeof g_curLangName, "%s", (li > 0 && g_langs[li]) ? g_langs[li] : "");
						build_vers();
						nav_to_screen(S_VER, 1);
					}
				}
			}
			if (act & SCE_CTRL_SQUARE) {
				nav_to_screen(S_DISCOVER, 0);
				gh_apply_search(g_discQuery, 0);
			}
			if (act & SCE_CTRL_TRIANGLE) {
				char q[64];
				if (ime_input("Search languages / versions", g_filter, q, sizeof q)) {
					snprintf(g_filter, sizeof g_filter, "%s", q);
					build_langs(); sync_cur_lang_idx();
					g_sel = g_top = 0;
				}
			}
			if ((act & SCE_CTRL_START) && count_sel() > 0) { download_selected(); build_langs(); sync_cur_lang_idx(); if (g_prim >= 0 && !g_nlines) wrap_chapter(); }
			if (act & SCE_CTRL_CIRCLE) {
				if (SETUP_BACK()) { save_screen_pos(S_LANG); g_prevScreen = S_LANG; g_screen = S_SETUP; }
				else go_home();
			}
			break;
		case S_DISCOVER:
			if (list_touch(g_nrepos, 162, 452, 58, &g_top, &g_sel)) act |= SCE_CTRL_CROSS;
			else if (g_tStart) {
				if (g_ty >= 48 && g_ty <= 88 && g_discQuery[0] && g_tx >= SCR_W - 212 && g_tx <= SCR_W - 128) {
					g_discQuery[0] = 0; g_sel = g_top = 0; gh_apply_search("", 0);
				}
				else if (g_ty >= 48 && g_ty <= 88 && g_tx >= 20 && g_tx <= SCR_W - 20) act |= SCE_CTRL_TRIANGLE;
				else if (g_ty >= 494 && g_tx < 180) act |= SCE_CTRL_CIRCLE;
			}
			if (act & SCE_CTRL_TRIANGLE) {
				char q[64];
				if (ime_input("Search language, version, or owner/repo", g_discQuery, q, sizeof q)) {
					snprintf(g_discQuery, sizeof g_discQuery, "%s", q);
					if (strchr(q, '/') && !strchr(q, ' ')) {
						gh_inspect_and_add_repo(q, "master");
					} else {
						g_sel = g_top = 0;
						gh_apply_search(g_discQuery, 0);
					}
				}
			}
			if (act & SCE_CTRL_SQUARE) { g_sel = g_top = 0; gh_apply_search(g_discQuery, 1); }
			if (act & SCE_CTRL_CROSS && g_nrepos > 0 && g_sel >= 0 && g_sel < g_nrepos) {
				gh_inspect_and_add_repo(g_repos[g_sel].full, g_repos[g_sel].branch);
			}
			if (act & SCE_CTRL_CIRCLE) {
				save_screen_pos(S_DISCOVER);
				build_langs(); sync_cur_lang_idx();
				g_prevScreen = S_DISCOVER;
				g_screen = S_LANG;
				if (g_scrInit[S_LANG]) { g_sel = g_scrSel[S_LANG]; g_top = g_scrTop[S_LANG]; }
				else { g_sel = 0; g_top = 0; }
				int maxL = g_nlangs + LANG_OFF() - 1;
				if (g_sel > maxL) g_sel = maxL >= 0 ? maxL : 0;
				if (g_top > g_sel) g_top = g_sel;
			}
			break;
		case S_VER:
			if (list_touch(n, 62, 454, 56, &g_top, &g_sel)) act |= SCE_CTRL_CROSS;
			else if (g_tStart) {
				if (g_filter[0] && g_ty < HEADER_H && g_tx > SCR_W - 220) act |= SCE_CTRL_TRIANGLE;
				else if (g_ty >= 494 && g_tx > SCR_W - 280) act |= SCE_CTRL_START;
				else if (g_ty >= 494 && g_tx < 160) act |= SCE_CTRL_CIRCLE;
			}
			if (act & SCE_CTRL_CROSS && g_nv > 0 && g_sel >= 0 && g_sel < g_nv) g_src[g_vidx[g_sel]].sel = !g_src[g_vidx[g_sel]].sel;
			if (act & SCE_CTRL_TRIANGLE) {
				char q[64];
				if (ime_input("Search versions", g_filter, q, sizeof q)) {
					snprintf(g_filter, sizeof g_filter, "%s", q);
					build_langs(); sync_cur_lang_idx(); build_vers();
					g_sel = g_top = 0;
				}
			}
			if ((act & SCE_CTRL_START) && count_sel() > 0) {
				download_selected();
				build_langs(); sync_cur_lang_idx(); build_vers();
				if (g_sel >= g_nv) g_sel = g_nv > 0 ? g_nv - 1 : 0;
				if (g_top > g_sel) g_top = g_sel;
			}
			if (act & SCE_CTRL_CIRCLE) {
				save_screen_pos(S_VER);
				build_langs(); sync_cur_lang_idx();
				g_prevScreen = S_VER;
				g_screen = S_LANG;
				if (g_scrInit[S_LANG]) { g_sel = g_scrSel[S_LANG]; g_top = g_scrTop[S_LANG]; }
				else { g_sel = 0; g_top = 0; }
				int maxL = g_nlangs + LANG_OFF() - 1;
				if (g_sel > maxL) g_sel = maxL >= 0 ? maxL : 0;
				if (g_top > g_sel) g_top = g_sel;
			}
			break;
		case S_LIST:
			if (list_touch(n, 60, 468, 44, &g_top, &g_sel)) act |= SCE_CTRL_CROSS;
			else if (g_tStart) {
				if (g_ty >= 494 && g_tx < 160) act |= SCE_CTRL_CIRCLE;
				else if (g_listKind == LK_VERSIONS && g_ty < HEADER_H && g_tx > SCR_W - 300) act |= SCE_CTRL_TRIANGLE;
			}
			if (act & SCE_CTRL_CIRCLE) go_home();
			if (g_listKind == LK_VERSIONS) {
				if (act & SCE_CTRL_SQUARE) { enter_picker(); break; }
				if (act & SCE_CTRL_TRIANGLE) open_drop_for_ver(0);
				if (n && (act & SCE_CTRL_CROSS)) open_drop_veract(g_sel);
			} else if (g_listKind == LK_CMP && n) {
				if (act & SCE_CTRL_CROSS) { set_compare(g_sel); if (g_prim >= 0) wrap_chapter(); go_home(); }
			} else if (g_listKind >= LK_SEARCH && n) {
				if (g_listKind == LK_SESS && (act & SCE_CTRL_CROSS)) {
					if (g_rows[g_sel].kind >= 0) {
						g_activeSess = g_rows[g_sel].kind;
						g_sess[g_activeSess].read = now_local();
					} else {
						g_activeSess = -1;
					}
					open_chapter(g_rows[g_sel].b, g_rows[g_sel].c, g_rows[g_sel].v);
					break;
				}
				if (g_listKind == LK_SESS && (act & SCE_CTRL_TRIANGLE)) {
					if (g_rows[g_sel].kind >= 0) {
						int k = g_rows[g_sel].kind, sv = g_sel;
						char l1[120];
						snprintf(l1, sizeof l1, "Remove saved session (%s %d:%d)?", book_name(g_sess[k].b), g_sess[k].c, g_sess[k].v);
						if (message_box(l1, "This cannot be undone.", 1)) {
							for (int i = k; i + 1 < g_nsess; i++) g_sess[i] = g_sess[i + 1];
							g_nsess--;
							if (g_activeSess == k) g_activeSess = -1;
							else if (g_activeSess > k) g_activeSess--;
							save_all(); open_sessions();
							g_sel = sv < g_nrows ? sv : g_nrows - 1;
							if (g_sel < 0) g_sel = 0;
						}
						break;
					} else if (g_rows[g_sel].kind <= -2) {
						int sv = g_sel;
						Row r = g_rows[g_sel];
						char l1[120];
						snprintf(l1, sizeof l1, "Remove bookmark (%s %d:%d)?", book_name(r.b), r.c, r.v);
						if (message_box(l1, "This cannot be undone.", 1)) {
							remove_item(0, r.b, r.c, r.v, r.v);
							open_sessions();
							g_sel = sv < g_nrows ? sv : g_nrows - 1;
							if (g_sel < 0) g_sel = 0;
						}
						break;
					}
				}
				if (act & SCE_CTRL_CROSS) {
					if (g_listKind == LK_SEARCH && g_rows[g_sel].kind == -10) {
						g_book = g_rows[g_sel].b; g_sel = 0; g_top = 0; g_screen = S_CHAPTERS;
					} else {
						g_activeSess = -1; open_chapter(g_rows[g_sel].b, g_rows[g_sel].c, g_rows[g_sel].v);
					}
				}
				if (g_listKind == LK_MARKS && (act & SCE_CTRL_TRIANGLE)) {
					Row r = g_rows[g_sel];
					remove_item(r.kind, r.b, r.c, r.v, r.v2);
					do_marks();
				}
			}
			break;
		case S_SETTINGS:
			if (rep & SCE_CTRL_UP && g_sel > 0) g_sel--;
			if (rep & SCE_CTRL_DOWN && g_sel < 2) g_sel++;
			if (g_tStart) {
				if (g_ty >= 494 && g_tx < 160) act |= SCE_CTRL_CIRCLE;
				else if (g_tx >= 40 && g_tx <= SCR_W - 40 && g_ty >= 78 && g_ty < 78 + 3 * 70) {
					int row = (g_ty - 78) / 70;
					if (row >= 0 && row < 3 && g_ty - 78 - row * 70 < 56) {
						g_sel = row;
						act |= SCE_CTRL_CROSS;
					}
				}
			}
			if (act & SCE_CTRL_CROSS) {
				if (g_sel == 0) open_drop_applang();
				else if (g_sel == 1) open_drop_theme();
				else if (g_sel == 2) message_box(tr(T_UPDATE), tr(T_UPDATE_MSG), 0);
			}
			if (act & SCE_CTRL_CIRCLE) go_home();
			break;
		case S_CARDS:
			cards_input(down, rep);
			break;
		case S_GUIDE:
			guide_input(down, rep);
			break;
		case S_GUIDE_LESSON:
			guide_lesson_input(down, rep, &pad);
			break;
		case S_READ:
			if (g_noteShow) note_panel_input(down);
			else reader_input(down, rep, held, &pad);
			break;
		}

		if (g_screen == S_READ && g_layout != 0 && fabsf(g_dragX) > 1.0f) prepare_curl_textures();
		n = screen_item_count();
		if (g_screen != S_READ) {
			if (n <= 0) { g_sel = 0; g_top = 0; }
			else if (g_sel >= n) g_sel = n - 1;
		}
		begin_frame();
		switch (g_screen) {
		case S_HOME:
			draw_home();
			break;
		case S_BOOKS: {
			char rh[48];
			snprintf(rh, sizeof rh, "{O} %s", tr(T_HOME));
			bars(tr(T_BROWSE_BOOKS), NULL, NULL);
			draw_list(nbk(), row_book, g_sel, &g_top, 44, 60, 468);
			draw_bot_bar(rh, "{D} Navigate    {X} Open Book", NULL, 0);
			break; }
		case S_CHAPTERS: {
			char ht[96];
			snprintf(ht, sizeof ht, "%s - Choose Chapter", book_name(g_book));
			bars(ht, NULL, NULL);
			int cols = 10, cw = 88, ch = 74, x0 = 40, y0 = 64, rows = 5;
			int top = (g_sel / cols) >= rows ? g_sel / cols - rows + 1 : 0;
			for (int i = 0; i < n; i++) {
				int r = i / cols - top, c = i % cols;
				if (r < 0 || r >= rows) continue;
				int x = x0 + c * cw + 5, y = y0 + r * ch + 5;
				int cur = (i + 1 == g_chap), sel = (i == g_sel);
				if (sel) rrect(x, y, 78, 64, 12, col_sel());
				else if (cur) rrect_border2(x, y, 78, 64, 12, col_acc(), col_surf());
				else rrect(x, y, 78, 64, 12, col_surf());
				char s[8]; snprintf(s, sizeof s, "%d", i + 1);
				int tx = x + (78 - twidth_b(1.2f, s)) / 2;
				unsigned int tc = (sel || cur) ? col_acc() : col_fg();
				text_b(tx, text_y_center(y, 64, 1.2f), tc, 1.2f, s);
			}
			draw_bot_bar("{O} Back", "{D} Navigate    {X} Open Chapter", NULL, 0);
			break; }
		case S_SETUP:
			draw_setup_screen();
			break;
		case S_LANG:
			draw_lang_screen(n);
			break;
		case S_DISCOVER:
			draw_discover_screen();
			break;
		case S_LOCAL:
			draw_local_screen();
			break;
		case S_VER: {
			char t[120];
			const char *lbl = g_curLangName[0] ? (g_filter[0] && g_curLang < 0 ? "Search" : g_curLangName) : (g_filter[0] ? "Search" : "Popular");
			snprintf(t, sizeof t, "Import - %s", lbl);
			bars(t, g_filter[0] ? g_filter : NULL, NULL);
			draw_ver_list(n, g_sel, &g_top, 56, 62, 454);
			int cs = count_sel();
			char rb[64];
			if (cs > 0) snprintf(rb, sizeof rb, "{M} Download selected (%d)", cs);
			draw_bot_bar("{O} Back", "{T} Search    {X} Select", cs > 0 ? rb : NULL, 1);
			break; }
		case S_LIST: {
			char pm[80];
			snprintf(pm, sizeof pm, "{T} %s: %s", tr(T_COMPARE_MODE), g_cmp >= 0 ? tr(T_ON) : tr(T_OFF));
			bars(g_msg, g_listKind == LK_VERSIONS ? pm : NULL, NULL);
			if (g_listKind <= LK_CMP) { g_rowActFn = inst_active; g_rowNoteFn = inst_note; draw_list(g_ninst, row_inst, g_sel, &g_top, 44, 60, 468); g_rowActFn = NULL; g_rowNoteFn = NULL; }
			else draw_list(g_nrows, row_row, g_sel, &g_top, 44, 60, 468);
			const char *mid = g_listKind == LK_VERSIONS ? "{S} Import   {T} Parallel Mode   {X} Options"
				: (g_listKind == LK_MARKS || g_listKind == LK_SESS) ? "{T} Remove   {X} Open"
				: g_listKind == LK_CMP ? "{X} Select" : "{X} Open";
			draw_bot_bar("{O} Back", mid, NULL, 0);
			break; }
		case S_SETTINGS:
			draw_settings_screen();
			break;
		case S_CARDS:
			draw_cards();
			break;
		case S_GUIDE:
			draw_guide();
			break;
		case S_GUIDE_LESSON:
			draw_guide_lesson();
			break;
		case S_READ:
			draw_reader();
			draw_note_panel();
			break;
		}
		draw_dropdown();
		{
			static int sigInit = 0, sessDirty = 0, sessIdle = 0;
			static unsigned lastSig = 0, lastPosSig = 0;
			unsigned sig = (unsigned)g_night | (unsigned)g_sizeIdx << 1 | (unsigned)g_layout << 5 | (unsigned)g_bold << 7 | (unsigned)g_theme << 8 | (unsigned)g_appLang << 13 | ((unsigned)g_book * 2654435761u + (unsigned)g_chap * 40503u);
			unsigned posSig = (unsigned)g_book * 2654435761u + (unsigned)g_chap * 40503u + (unsigned)g_cur;
			if (!sigInit) { sigInit = 1; lastSig = sig; lastPosSig = posSig; }
			else if (sig != lastSig) { lastSig = sig; lastPosSig = posSig; sessDirty = 0; save_all(); }
			else if (g_screen == S_READ && g_activeSess >= 0) {
				if (posSig != lastPosSig) {
					lastPosSig = posSig;
					sess_sync_active();
					sessDirty = 1;
					sessIdle = 0;
				} else if (sessDirty && !rep && !g_tNow) {
					if (++sessIdle >= 20) {
						sessDirty = 0;
						save_all();
					}
				}
			} else {
				lastPosSig = posSig;
				sessDirty = 0;
			}
		}
		end_frame();
		if (g_screen == S_LANG && g_prim >= 0 && g_nlines == 0) wrap_chapter();
	}

	save_all();
	ui_icons_fini();
	btn_icons_fini();
	font_fini();
	vita2d_fini();
	sysfont_fini();
	sceKernelExitProcess(0);
	return 0;
}
