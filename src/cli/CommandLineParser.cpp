#include "cli/CommandLineParser.h"

#include <cwchar>
#include <cstdlib>

namespace monosort {

namespace {

bool Eq(const wchar_t* a, const wchar_t* b) {
    return std::wcscmp(a, b) == 0;
}

// Records a primary verb, flagging an error if one was already chosen.
void SetVerb(Options& opt, Verb v, const wchar_t* flag) {
    if (opt.verb != Verb::None && opt.verb != Verb::Help) {
        opt.parseError = true;
        opt.errorMessage = std::wstring(L"Conflicting command: ") + flag +
                           L" cannot be combined with another command.";
        return;
    }
    opt.verb = v;
}

} // namespace

const wchar_t* UsageText() {
    return
        L"Monosort - targeted desktop icon sorter\n"
        L"\n"
        L"Usage: monosort.exe <command> [options]\n"
        L"\n"
        L"Commands:\n"
        L"  --sort-type            Sort the target monitor by type, then by name.\n"
        L"  --sort-name            Sort the target monitor by name (A-Z).\n"
        L"  --sort-size            Sort the target monitor by size (largest first).\n"
        L"  --sort-date            Sort the target monitor by date modified (newest first).\n"
        L"  --save-layout          Save all desktop icon positions to the layout file.\n"
        L"  --restore-layout       Restore icon positions from the layout file.\n"
        L"  --list-monitors        Print detected monitors and exit.\n"
        L"  --install              Install the desktop cascading context menu (UAC).\n"
        L"  --uninstall            Remove the context menu (UAC).\n"
        L"  --help, -h             Show this help.\n"
        L"\n"
        L"Options:\n"
        L"  --monitor <N>          1-based monitor index for the sort commands.\n"
        L"                         If omitted, the monitor under the cursor is used.\n"
        L"  --layout-file <path>   Override the default layout JSON path\n"
        L"                         (default: %APPDATA%\\Monosort\\layout.json).\n";
}

Options ParseCommandLine(int argc, wchar_t** argv) {
    Options opt;

    for (int i = 1; i < argc; ++i) {
        const wchar_t* arg = argv[i];

        if (Eq(arg, L"--help") || Eq(arg, L"-h")) {
            opt.verb = Verb::Help;
        } else if (Eq(arg, L"--sort-type")) {
            SetVerb(opt, Verb::Sort, arg);
            opt.sortKey = SortKey::Type;
        } else if (Eq(arg, L"--sort-name")) {
            SetVerb(opt, Verb::Sort, arg);
            opt.sortKey = SortKey::Name;
        } else if (Eq(arg, L"--sort-size")) {
            SetVerb(opt, Verb::Sort, arg);
            opt.sortKey = SortKey::Size;
        } else if (Eq(arg, L"--sort-date")) {
            SetVerb(opt, Verb::Sort, arg);
            opt.sortKey = SortKey::Date;
        } else if (Eq(arg, L"--save-layout")) {
            SetVerb(opt, Verb::SaveLayout, arg);
        } else if (Eq(arg, L"--restore-layout")) {
            SetVerb(opt, Verb::RestoreLayout, arg);
        } else if (Eq(arg, L"--list-monitors")) {
            SetVerb(opt, Verb::ListMonitors, arg);
        } else if (Eq(arg, L"--install")) {
            SetVerb(opt, Verb::Install, arg);
        } else if (Eq(arg, L"--uninstall")) {
            SetVerb(opt, Verb::Uninstall, arg);
        } else if (Eq(arg, L"--monitor")) {
            if (i + 1 >= argc) {
                opt.parseError = true;
                opt.errorMessage = L"--monitor requires a numeric argument.";
                return opt;
            }
            wchar_t* end = nullptr;
            long value = std::wcstol(argv[++i], &end, 10);
            if (end == argv[i] || *end != L'\0' || value < 1) {
                opt.parseError = true;
                opt.errorMessage = L"--monitor expects a positive integer (1-based).";
                return opt;
            }
            opt.hasMonitor = true;
            opt.monitor = static_cast<int>(value);
        } else if (Eq(arg, L"--layout-file")) {
            if (i + 1 >= argc) {
                opt.parseError = true;
                opt.errorMessage = L"--layout-file requires a path argument.";
                return opt;
            }
            opt.layoutFile = argv[++i];
        } else {
            opt.parseError = true;
            opt.errorMessage = std::wstring(L"Unknown argument: ") + arg;
            return opt;
        }

        if (opt.parseError) return opt;
    }

    if (opt.verb == Verb::None) {
        opt.verb = Verb::Help;
    }
    return opt;
}

} // namespace monosort
