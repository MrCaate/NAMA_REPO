/*
 ============================================================================
  KALKULATOR PENGENCERAN  -  M1.V1 = M2.V2
  Versi C++ konsol interaktif, single file, tanpa library eksternal.
 ============================================================================

  Kompilasi:
    Linux/macOS :  g++ -std=c++17 -O2 -o pengenceran kalkulator-pengenceran.cpp
    Windows     :  g++ -std=c++17 -O2 -o pengenceran.exe kalkulator-pengenceran.cpp
                   (atau: cl /EHsc kalkulator-pengenceran.cpp)

  Menjalankan :
    ./pengenceran            (Linux/macOS)
    pengenceran.exe          (Windows)

  File data yang dibuat otomatis di folder saat ini:
    pengenceran.cfg          -> jumlah desimal & kerapatan
    pengenceran_history.txt  -> riwayat perhitungan (maks. 10)

  Desimal boleh ditulis memakai titik atau koma: 33.5 atau 33,5
 ============================================================================
*/

#include <iostream>
#include <iomanip>
#include <sstream>
#include <fstream>
#include <string>
#include <vector>
#include <cmath>
#include <cctype>
#include <cstdlib>
#include <ctime>
#include <algorithm>

using namespace std;

/* ------------------------------------------------------------------ */
/*  Struktur data                                                       */
/* ------------------------------------------------------------------ */

struct Config {
    int decimals = 2;
    double density = 1.0;   // g/mL
};
Config cfg;

const string CFG_FILE = "pengenceran.cfg";
const string HIS_FILE = "pengenceran_history.txt";

struct Unit {
    string name;
    string family;
    double factor;
    bool needDensity;
};

static const vector<Unit> CONC_UNITS = {
    {"M",    "molar",  1.0,   false},
    {"mM",   "molar",  1e-3,  false},
    {"uM",   "molar",  1e-6,  false},
    {"nM",   "molar",  1e-9,  false},
    {"ppm",  "massa",  1.0,   false},
    {"mg/L", "massa",  1.0,   false},
    {"%",    "persen", 1.0,   false}
};

static const vector<Unit> VOL_UNITS = {
    {"mL", "volume", 1.0,   false},
    {"L",  "volume", 1000.0,false},
    {"uL", "volume", 0.001, false},
    {"g",  "massa",  1.0,   true}
};

/* indeks: 0 = M1, 1 = V1, 2 = M2, 3 = V2 */
struct MainState {
    double val[4]    = {1.0, 10.0, 0.1, 100.0};
    string unit[4]   = {"M", "mL", "M", "mL"};
    string target    = "v1";
    bool computed    = false;
    double out[4]    = {0, 0, 0, 0};   // nilai akhir semua variabel (setelah hitung)
    string outUnit[4];
};
MainState mainState;

struct SolventState {
    double c1 = 35, m1 = 1000, c2 = 33;
    string nama = "air";
    bool computed = false;
    double m2 = 0, tambah = 0;
};
SolventState solState;

struct HistoryEntry {
    bool solvent = false;
    string target;
    double val[4] = {0, 0, 0, 0};
    string unit[4];
    double c1 = 0, m1 = 0, c2 = 0;
    string nama;
    string summary;
};
vector<HistoryEntry> histories;

/* ------------------------------------------------------------------ */
/*  Utilitas teks & angka                                              */
/* ------------------------------------------------------------------ */

static string trim(const string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

// Menerima: 1000 | 1000.5 | 1000,5 | 1.000,5
static double parseNum(const string& input) {
    string s;
    for (char c : trim(input)) if (!isspace(static_cast<unsigned char>(c))) s += c;
    if (s.empty()) return NAN;
    bool comma = s.find(',') != string::npos;
    bool dot   = s.find('.') != string::npos;
    if (comma && dot) {
        string t;
        for (char c : s) if (c != '.') t += (c == ',' ? '.' : c);
        s = t;
    } else if (comma) {
        for (char& c : s) if (c == ',') c = '.';
    } else if (count(s.begin(), s.end(), '.') > 1) {
        string t;
        for (char c : s) if (c != '.') t += c;
        s = t;
    }
    char* end = nullptr;
    double v = strtod(s.c_str(), &end);
    if (end == s.c_str()) return NAN;
    return v;
}

// Format hasil sesuai jumlah desimal yang diatur (titik ribuan, koma desimal)
static string fmt(double x, int d) {
    if (!isfinite(x)) return "-";
    if (x != 0.0 && (fabs(x) >= 1e9 || fabs(x) < 1e-6)) {
        ostringstream o;
        o << scientific << setprecision(max(0, d)) << x;
        string s = o.str();
        for (char& c : s) if (c == '.') c = ',';
        return s;
    }
    ostringstream o;
    o << fixed << setprecision(d) << x;
    string s = o.str();
    size_t dot = s.find('.');
    string ip = (dot == string::npos) ? s : s.substr(0, dot);
    string fp = (dot == string::npos) ? "" : s.substr(dot + 1);
    string sign;
    if (!ip.empty() && ip[0] == '-') { sign = "-"; ip.erase(0, 1); }
    string group;
    for (size_t i = 0; i < ip.size(); ++i) {
        if (i > 0 && (ip.size() - i) % 3 == 0) group += '.';
        group += ip[i];
    }
    string out = sign + group;
    if (d > 0) out += "," + fp;
    return out;
}

// Angka mentah untuk langkah substitusi (tanpa pemisah ribuan)
static string raw(double x) {
    ostringstream o;
    o << setprecision(10) << x;
    return o.str();
}

static string aman(const string& s) {
    string out;
    for (char c : s) {
        if (c == '|' || c == '\n' || c == '\r') out += '_';
        else out += c;
    }
    return trim(out);
}

static string waktuSekarang() {
    time_t t = time(nullptr);
    tm* p = localtime(&t);
    char buf[32];
    strftime(buf, sizeof(buf), "%d-%m-%Y %H:%M", p);
    return string(buf);
}

static string readLine(const string& prompt) {
    cout << prompt;
    string s;
    getline(cin, s);
    return trim(s);
}

static int readInt(const string& prompt, int lo, int hi) {
    while (true) {
        string s = readLine(prompt);
        double v = parseNum(s);
        if (isfinite(v) && v >= lo && v <= hi && fabs(v - round(v)) < 1e-12)
            return static_cast<int>(round(v));
        cout << "   Masukkan angka " << lo << "-" << hi << ".\n";
    }
}

static double readPositif(const string& prompt, double def) {
    while (true) {
        string s = readLine(prompt + " [" + raw(def) + "]: ");
        if (s.empty()) return def;
        double v = parseNum(s);
        if (isfinite(v) && v > 0) return v;
        cout << "   Harus angka lebih dari 0.\n";
    }
}

static void pauseLayar() {
    cout << "\nTekan Enter untuk melanjutkan...";
    string dummy;
    getline(cin, dummy);
}

/* ------------------------------------------------------------------ */
/*  Satuan & konversi                                                  */
/* ------------------------------------------------------------------ */

static const Unit* cariUnit(const vector<Unit>& list, const string& name) {
    for (const Unit& u : list) if (u.name == name) return &u;
    return nullptr;
}

static string pilihUnit(bool volume) {
    const vector<Unit>& list = volume ? VOL_UNITS : CONC_UNITS;
    cout << "   Pilih satuan " << (volume ? "volume/massa:" : "konsentrasi:") << "\n";
    for (size_t i = 0; i < list.size(); ++i)
        cout << "     " << (i + 1) << ". " << list[i].name << "\n";
    int p = readInt("   Nomor satuan: ", 1, static_cast<int>(list.size()));
    return list[p - 1].name;
}

static double keDasar(double v, const string& u, bool volume) {
    const Unit* p = cariUnit(volume ? VOL_UNITS : CONC_UNITS, u);
    if (!p) return NAN;
    if (volume && p->needDensity) return v / cfg.density;
    return v * p->factor;
}

static double dariDasar(double b, const string& u, bool volume) {
    const Unit* p = cariUnit(volume ? VOL_UNITS : CONC_UNITS, u);
    if (!p) return NAN;
    if (volume && p->needDensity) return b * cfg.density;
    return b / p->factor;
}

static string keluarga(const string& u) {
    const Unit* p = cariUnit(CONC_UNITS, u);
    return p ? p->family : "";
}

/* ------------------------------------------------------------------ */
/*  Config & riwayat                                                   */
/* ------------------------------------------------------------------ */

static void muatConfig() {
    ifstream f(CFG_FILE);
    if (!f) return;
    string line;
    if (!getline(f, line)) return;
    stringstream ss(line);
    string a, b;
    if (getline(ss, a, '|') && getline(ss, b, '|')) {
        int d = atoi(a.c_str());
        double r = parseNum(b);
        if (d >= 0 && d <= 8) cfg.decimals = d;
        if (isfinite(r) && r > 0) cfg.density = r;
    }
}

static void simpanConfig() {
    ofstream f(CFG_FILE);
    f << cfg.decimals << "|" << raw(cfg.density) << "\n";
}

static void muatRiwayat() {
    histories.clear();
    ifstream f(HIS_FILE);
    string line;
    while (getline(f, line)) {
        if (line.empty()) continue;
        stringstream ss(line);
        string tipe;
        getline(ss, tipe, '|');
        HistoryEntry e;
        if (tipe == "M") {
            string fld[9];
            for (int i = 0; i < 9; ++i)
                if (!getline(ss, fld[i], '|')) fld[i] = "";
            e.solvent = false;
            e.target = fld[0];
            if (e.target.empty()) e.target = "v1";
            for (int i = 0; i < 4; ++i) {
                e.val[i] = parseNum(fld[1 + i * 2]);
                e.unit[i] = fld[2 + i * 2];
                if (!isfinite(e.val[i])) e.val[i] = 0;
                if (e.unit[i].empty()) e.unit[i] = (i % 2 == 0 ? "M" : "mL");
            }
            int ti = (e.target == "m1") ? 0 : (e.target == "v1") ? 1 :
                     (e.target == "m2") ? 2 : 3;
            const char* syms[4] = {"M1", "V1", "M2", "V2"};
            e.summary = "Cari " + string(syms[ti]) + " = " + fmt(e.val[ti], cfg.decimals)
                      + " " + e.unit[ti];
        } else if (tipe == "S") {
            string a, b, c, n;
            getline(ss, a, '|'); getline(ss, b, '|');
            getline(ss, c, '|'); getline(ss, n, '|');
            e.solvent = true;
            e.c1 = parseNum(a); e.m1 = parseNum(b); e.c2 = parseNum(c);
            e.nama = n.empty() ? "air" : n;
            e.summary = "C1=" + raw(e.c1) + "%, m1=" + raw(e.m1) + " g, C2=" + raw(e.c2) + "%";
        }
        if (!e.summary.empty()) histories.push_back(e);
    }
}

static void simpanRiwayat() {
    ofstream f(HIS_FILE);
    for (const HistoryEntry& e : histories) {
        if (e.solvent) {
            f << "S|" << raw(e.c1) << "|" << raw(e.m1) << "|" << raw(e.c2)
              << "|" << aman(e.nama) << "\n";
        } else {
            f << "M|" << e.target;
            for (int i = 0; i < 4; ++i)
                f << "|" << raw(e.val[i]) << "|" << e.unit[i];
            f << "\n";
        }
    }
}

static void tambahRiwayat(const HistoryEntry& e) {
    histories.insert(histories.begin(), e);
    if (histories.size() > 10) histories.resize(10);
    simpanRiwayat();
}

/* ------------------------------------------------------------------ */
/*  Hitung pengenceran (kalkulator utama)                              */
/* ------------------------------------------------------------------ */

static string simbol(int i) {
    const char* s[4] = {"M1", "V1", "M2", "V2"};
    return s[i];
}

static void hitungUtama(bool simpan) {
    int target = (mainState.target == "m1") ? 0 :
                 (mainState.target == "v1") ? 1 :
                 (mainState.target == "m2") ? 2 : 3;

    for (int i = 0; i < 4; ++i) {
        if (i == target) continue;
        if (!isfinite(mainState.val[i]) || mainState.val[i] <= 0) {
            cout << "\nError: " << simbol(i) << " harus berupa angka lebih dari 0.\n";
            return;
        }
    }

    bool pakaiGram = false;
    for (int i = 0; i < 4; ++i) {
        const Unit* p = cariUnit(VOL_UNITS, mainState.unit[i]);
        if (p && p->needDensity) pakaiGram = true;
    }
    if (pakaiGram && (!isfinite(cfg.density) || cfg.density <= 0)) {
        cout << "\nError: kerapatan harus lebih dari 0 g/mL.\n";
        return;
    }
    if (keluarga(mainState.unit[0]) != keluarga(mainState.unit[2])) {
        cout << "\nError: M1 dan M2 harus satu keluarga satuan: "
                "M/mM/uM/nM, ppm/mg/L, atau %.\n";
        return;
    }

    double b[4] = {0, 0, 0, 0};
    for (int i = 0; i < 4; ++i)
        if (i != target)
            b[i] = keDasar(mainState.val[i], mainState.unit[i], (i == 1 || i == 3));

    double hasil;
    if (target == 0)      hasil = b[2] * b[3] / b[1];   // M1 = M2.V2 / V1
    else if (target == 1) hasil = b[2] * b[3] / b[0];   // V1 = M2.V2 / M1
    else if (target == 2) hasil = b[0] * b[1] / b[3];   // M2 = M1.V1 / V2
    else                  hasil = b[0] * b[1] / b[2];   // V2 = M1.V1 / M2

    if (!isfinite(hasil) || hasil <= 0) {
        cout << "\nError: hasil tidak valid. Periksa kembali input.\n";
        return;
    }

    double hasilSatuan = dariDasar(hasil, mainState.unit[target], (target == 1 || target == 3));
    b[target] = hasil;   // lengkapi nilai dasar untuk faktor pengenceran
    for (int i = 0; i < 4; ++i) {
        mainState.out[i] = (i == target) ? hasilSatuan : mainState.val[i];
        mainState.outUnit[i] = mainState.unit[i];
    }
    mainState.computed = true;

    string F = fmt(b[0] / b[2], cfg.decimals);

    const char* rumus[4] = {
        "M1 = (M2 x V2) / V1",
        "V1 = (M2 x V2) / M1",
        "M2 = (M1 x V1) / V2",
        "V2 = (M1 x V1) / M2"
    };
    int num[2], den;
    if (target == 0)      { num[0] = 2; num[1] = 3; den = 1; }
    else if (target == 1) { num[0] = 2; num[1] = 3; den = 0; }
    else if (target == 2) { num[0] = 0; num[1] = 1; den = 3; }
    else                  { num[0] = 0; num[1] = 1; den = 2; }

    cout << "\n============================================================\n";
    cout << " HASIL PERHITUNGAN\n";
    cout << "============================================================\n";
    cout << " " << simbol(target) << " = " << fmt(hasilSatuan, cfg.decimals)
         << " " << mainState.unit[target] << "\n";
    cout << " Faktor pengenceran = " << F << "x";
    double fval = parseNum(F);
    if (isfinite(fval) && fval > 1) cout << "  (pengenceran 1 : " << F << ")";
    else if (isfinite(fval) && fval < 1) cout << "  (pemekatan)";
    cout << "\n\n";
    cout << " Rumus & substitusi:\n";
    cout << "   " << rumus[target] << "\n";
    cout << "   = ( " << raw(mainState.val[num[0]]) << " " << mainState.unit[num[0]]
         << " x " << raw(mainState.val[num[1]]) << " " << mainState.unit[num[1]] << " )"
         << " / ( " << raw(mainState.val[den]) << " " << mainState.unit[den] << " )\n";
    cout << "   = " << simbol(target) << " " << fmt(hasilSatuan, cfg.decimals)
         << " " << mainState.unit[target] << "\n";
    cout << "============================================================\n";

    if (simpan) {
        HistoryEntry e;
        e.solvent = false;
        e.target = mainState.target;
        for (int i = 0; i < 4; ++i) {
            e.val[i] = mainState.out[i];
            e.unit[i] = mainState.outUnit[i];
        }
        e.summary = "Cari " + simbol(target) + " = " + fmt(hasilSatuan, cfg.decimals)
                  + " " + mainState.unit[target];
        tambahRiwayat(e);
    }
}

static void alurUtama() {
    cout << "\n---------- HITUNG PENGENCERAN ----------\n";
    cout << " Variabel yang dicari:\n";
    cout << "   1. M1  (konsentrasi awal)\n";
    cout << "   2. V1  (volume stok)\n";
    cout << "   3. M2  (konsentrasi akhir)\n";
    cout << "   4. V2  (volume akhir)\n";
    string pil = readLine(" Pilih (1-4): ");
    if (pil.empty()) return;
    int p = atoi(pil.c_str());
    if (p < 1 || p > 4) { cout << " Pilihan tidak valid.\n"; return; }
    int target = p - 1;
    mainState.target = (target == 0 ? "m1" : target == 1 ? "v1" : target == 2 ? "m2" : "v2");

    for (int i = 0; i < 4; ++i) {
        if (i == target) {
            cout << " " << simbol(i) << " -> dicari. ";
            mainState.unit[i] = pilihUnit(i == 1 || i == 3);
        } else {
            mainState.val[i] = readPositif(" " + simbol(i) + " = ", mainState.val[i]);
            cout << "   Satuan " << simbol(i) << " saat ini: " << mainState.unit[i] << "\n";
            string ganti = readLine("   Ganti satuan? (y/N): ");
            if (!ganti.empty() && (ganti[0] == 'y' || ganti[0] == 'Y'))
                mainState.unit[i] = pilihUnit(i == 1 || i == 3);
        }
    }
    hitungUtama(true);
}

/* ------------------------------------------------------------------ */
/*  Penambahan pelarut                                                 */
/* ------------------------------------------------------------------ */

static void hitungSolvent(bool simpan) {
    solState.computed = false;
    if (!isfinite(solState.c1) || solState.c1 <= 0 ||
        !isfinite(solState.m1) || solState.m1 <= 0 ||
        !isfinite(solState.c2) || solState.c2 <= 0) {
        cout << "\nError: C1, m1, dan C2 harus lebih dari 0.\n";
        return;
    }
    if (solState.c1 > 100 || solState.c2 > 100) {
        cout << "\nError: kadar tidak boleh lebih dari 100%.\n";
        return;
    }
    if (solState.c2 > solState.c1) {
        cout << "\nError: kadar target lebih tinggi dari kadar awal. "
                "Untuk menaikkan kadar, pelarut harus dihilangkan (evaporasi).\n";
        return;
    }

    solState.m2 = solState.c1 * solState.m1 / solState.c2;
    solState.tambah = solState.m2 - solState.m1;
    solState.computed = true;
    string nama = solState.nama.empty() ? "pelarut" : solState.nama;

    cout << "\n============================================================\n";
    cout << " HASIL PENAMBAHAN PELARUT\n";
    cout << "============================================================\n";
    cout << " Massa akhir (m2)        : " << fmt(solState.m2, cfg.decimals) << " gram\n";
    cout << " " << nama << " ditambahkan : " << fmt(solState.tambah, cfg.decimals) << " gram\n";
    cout << " Kadar akhir             : " << fmt(solState.c2, cfg.decimals) << " %\n\n";
    cout << " 1. Hitung massa akhir\n";
    cout << "    " << raw(solState.c1) << "% x " << fmt(solState.m1, cfg.decimals)
         << " gram = " << raw(solState.c2) << "% x m2\n";
    cout << "    m2 = (" << raw(solState.c1) << " x " << fmt(solState.m1, cfg.decimals)
         << ") / " << raw(solState.c2) << " = " << fmt(solState.m2, cfg.decimals) << " gram\n";
    cout << " 2. Hitung jumlah " << nama << " yang perlu ditambahkan\n";
    cout << "    m_" << nama << " = " << fmt(solState.m2, cfg.decimals) << " - "
         << fmt(solState.m1, cfg.decimals) << " = " << fmt(solState.tambah, cfg.decimals)
         << " gram\n";
    cout << " Asumsi: % b/b dan tidak ada kehilangan massa saat pencampuran.\n";
    cout << "============================================================\n";

    if (simpan) {
        HistoryEntry e;
        e.solvent = true;
        e.c1 = solState.c1; e.m1 = solState.m1; e.c2 = solState.c2;
        e.nama = nama;
        e.summary = "C1=" + raw(e.c1) + "%, m1=" + raw(e.m1) + " g, C2=" + raw(e.c2) + "%";
        tambahRiwayat(e);
    }
}

static void alurSolvent() {
    cout << "\n---------- PENAMBAHAN PELARUT ----------\n";
    solState.c1 = readPositif(" C1  Kadar awal (%)", solState.c1);
    solState.m1 = readPositif(" m1  Massa awal (gram)", solState.m1);
    solState.c2 = readPositif(" C2  Kadar target (%)", solState.c2);
    string n = readLine(" Nama pelarut [" + solState.nama + "]: ");
    if (!n.empty()) solState.nama = aman(n);
    hitungSolvent(true);
}

static void ambilDariUtama() {
    cout << "\n---------- AMBIL DARI KALKULATOR UTAMA ----------\n";
    if (!mainState.computed) {
        cout << " Hitung dulu kalkulator utama sebelum mengambil datanya.\n";
        return;
    }
    if (mainState.outUnit[0] != "%" || mainState.outUnit[2] != "%" ||
        (mainState.outUnit[1] != "g" && mainState.outUnit[1] != "mL")) {
        cout << " Kalkulator utama harus memakai satuan % untuk M1/M2 "
                "dan g atau mL untuk V1.\n";
        return;
    }
    solState.c1 = mainState.out[0];
    solState.c2 = mainState.out[2];
    solState.m1 = (mainState.outUnit[1] == "g")
                ? mainState.out[1]
                : mainState.out[1] * cfg.density;
    cout << " Data diambil: C1=" << raw(solState.c1) << "%, m1="
         << raw(solState.m1) << " g, C2=" << raw(solState.c2) << "%\n";
    hitungSolvent(true);
}

/* ------------------------------------------------------------------ */
/*  Riwayat & pengaturan                                               */
/* ------------------------------------------------------------------ */

static void lihatRiwayat() {
    cout << "\n---------- RIWAYAT ----------\n";
    if (histories.empty()) {
        cout << " Belum ada perhitungan.\n";
        return;
    }
    for (size_t i = 0; i < histories.size(); ++i) {
        cout << " " << setw(2) << (i + 1) << ". "
             << (histories[i].solvent ? "[PELARUT] " : "[UTAMA]   ")
             << histories[i].summary << "\n";
    }
    string s = readLine("\n Nomor untuk 'Pakai lagi' (0 = kembali, -1 = hapus semua): ");
    double v = parseNum(s);
    if (!isfinite(v)) return;
    if (v == -1) {
        histories.clear();
        simpanRiwayat();
        cout << " Riwayat dihapus.\n";
        return;
    }
    int idx = static_cast<int>(round(v)) - 1;
    if (idx < 0 || idx >= static_cast<int>(histories.size())) return;
    const HistoryEntry& e = histories[idx];
    if (e.solvent) {
        solState.c1 = e.c1; solState.m1 = e.m1; solState.c2 = e.c2;
        solState.nama = e.nama.empty() ? "air" : e.nama;
        hitungSolvent(false);
    } else {
        for (int i = 0; i < 4; ++i) {
            mainState.val[i] = e.val[i];
            mainState.unit[i] = e.unit[i];
        }
        mainState.target = e.target.empty() ? "v1" : e.target;
        hitungUtama(false);
    }
}

static void pengaturan() {
    cout << "\n---------- PENGATURAN ----------\n";
    cout << " 1. Jumlah desimal hasil  : " << cfg.decimals << " (0-8)\n";
    cout << " 2. Kerapatan larutan     : " << fmt(cfg.density, 4) << " g/mL\n";
    cout << " 0. Kembali\n";
    int p = readInt(" Pilih: ", 0, 2);
    if (p == 1) {
        cfg.decimals = readInt(" Jumlah desimal (0-8): ", 0, 8);
        cout << " Desimal diatur ke " << cfg.decimals << ".\n";
        simpanConfig();
    } else if (p == 2) {
        cfg.density = readPositif(" Kerapatan (g/mL)", cfg.density);
        simpanConfig();
    }
}

static void bantuan() {
    cout << "\n---------- BANTUAN ----------\n";
    cout << " Rumus: M1.V1 = M2.V2\n";
    cout << "   M1 = konsentrasi stok      V1 = volume stok\n";
    cout << "   M2 = konsentrasi akhir     V2 = volume akhir\n\n";
    cout << " Satuan konsentrasi harus satu keluarga:\n";
    cout << "   molar  : M, mM, uM, nM\n";
    cout << "   massa  : ppm, mg/L\n";
    cout << "   persen : %\n";
    cout << " Satuan volume: mL, L, uL, g.\n";
    cout << " Untuk satuan g dipakai kerapatan (default 1 g/mL).\n";
    cout << " Desimal boleh ditulis dengan titik atau koma: 33.5 / 33,5\n";
    cout << " Menu 'Ambil dari kalkulator utama' mengisi C1, m1, C2 secara manual.\n";
}

/* ------------------------------------------------------------------ */
/*  Program utama                                                     */
/* ------------------------------------------------------------------ */

int main() {
    muatConfig();
    muatRiwayat();
    mainState.outUnit[0] = "M"; mainState.outUnit[1] = "mL";
    mainState.outUnit[2] = "M"; mainState.outUnit[3] = "mL";

    cout << "============================================================\n";
    cout << "        KALKULATOR PENGENCERAN  |  M1.V1 = M2.V2\n";
    cout << "============================================================\n";

    while (true) {
        cout << "\n Desimal: " << cfg.decimals
             << "   Kerapatan: " << fmt(cfg.density, 4) << " g/mL\n";
        cout << "------------------------------------------------------------\n";
        cout << "  1. Hitung pengenceran (cari M1 / V1 / M2 / V2)\n";
        cout << "  2. Penambahan pelarut\n";
        cout << "  3. Ambil dari kalkulator utama -> penambahan pelarut\n";
        cout << "  4. Riwayat (\"Pakai lagi\")\n";
        cout << "  5. Pengaturan\n";
        cout << "  6. Bantuan\n";
        cout << "  0. Keluar\n";
        cout << "------------------------------------------------------------\n";
        int pilih = readInt(" Pilih: ", 0, 6);

        if (pilih == 0) {
            cout << "\nSampai jumpa.\n";
            break;
        } else if (pilih == 1) {
            alurUtama();
        } else if (pilih == 2) {
            alurSolvent();
        } else if (pilih == 3) {
            ambilDariUtama();
        } else if (pilih == 4) {
            lihatRiwayat();
        } else if (pilih == 5) {
            pengaturan();
        } else if (pilih == 6) {
            bantuan();
        }
        if (pilih != 0) pauseLayar();
    }
    simpanConfig();
    return 0;
}
