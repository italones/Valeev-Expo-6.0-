// sorter.cpp
// Утилита: сортирует файлы в указанной папке по типам.
// Использование:
//   sorter <папка> [--apply]
// Без --apply работает в режиме предпросмотра (ничего не меняет).
// С --apply переносит файлы, но сначала создаёт резервную копию списка операций.

#include <iostream>
#include <filesystem>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <fstream>
#include <ctime>
#include <cctype>

namespace fs = std::filesystem;

static std::string to_lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c){ return std::tolower(c); });
    return s;
}

static std::string category_for(const fs::path& p) {
    std::string ext = to_lower(p.extension().string());
    if (ext == ".jpg" || ext == ".jpeg" || ext == ".png" || ext == ".gif" ||
        ext == ".bmp" || ext == ".webp" || ext == ".svg" || ext == ".heic")
        return "Images";
    if (ext == ".pdf" || ext == ".doc" || ext == ".docx" || ext == ".xls" ||
        ext == ".xlsx" || ext == ".ppt" || ext == ".pptx" || ext == ".txt" ||
        ext == ".md" || ext == ".csv" || ext == ".rtf" || ext == ".odt")
        return "Documents";
    if (ext == ".zip" || ext == ".rar" || ext == ".7z" || ext == ".tar" ||
        ext == ".gz" || ext == ".bz2" || ext == ".xz")
        return "Archives";
    if (ext == ".mp4" || ext == ".mkv" || ext == ".avi" || ext == ".mov" ||
        ext == ".wmv" || ext == ".webm")
        return "Video";
    if (ext == ".mp3" || ext == ".wav" || ext == ".flac" || ext == ".ogg" ||
        ext == ".aac" || ext == ".m4a")
        return "Audio";
    if (ext == ".exe" || ext == ".msi" || ext == ".apk" || ext == ".deb" ||
        ext == ".dmg")
        return "Installers";
    return "Other";
}

// Уникальное имя, если файл с таким именем уже есть в целевой папке
static fs::path unique_target(const fs::path& dir, const std::string& filename) {
    fs::path target = dir / filename;
    if (!fs::exists(target)) return target;

    fs::path stem = target.stem();
    fs::path ext = target.extension();
    for (int i = 1; i < 10000; ++i) {
        fs::path candidate = dir / (stem.string() + "_" + std::to_string(i) + ext.string());
        if (!fs::exists(candidate)) return candidate;
    }
    return target; // на практике не достигнем
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Использование: sorter <папка> [--apply]\n";
        return 1;
    }

    fs::path root = argv[1];
    bool apply = false;
    for (int i = 2; i < argc; ++i) {
        if (std::string(argv[i]) == "--apply") apply = true;
    }

    if (!fs::exists(root) || !fs::is_directory(root)) {
        std::cerr << "Ошибка: папка не найдена или это не папка: " << root << "\n";
        return 2;
    }

    // Собираем список файлов (только верхний уровень, без подпапок)
    std::vector<fs::path> files;
    for (const auto& entry : fs::directory_iterator(root)) {
        if (entry.is_regular_file()) files.push_back(entry.path());
    }

    if (files.empty()) {
        std::cout << "В папке нет файлов для сортировки: " << root << "\n";
        return 0;
    }

    // Группируем по категориям
    std::map<std::string, std::vector<fs::path>> groups;
    for (const auto& f : files) {
        groups[category_for(f)].push_back(f);
    }

    // Печатаем план
    std::cout << (apply ? "[РЕЖИМ: ПЕРЕНОС]" : "[РЕЖИМ: ПРЕДПРОСМОТР — ничего не меняется]")
              << "\nПапка: " << fs::absolute(root) << "\n";
    std::cout << "Найдено файлов: " << files.size() << "\n\n";

    for (auto& [cat, vec] : groups) {
        std::cout << "[" << cat << "] (" << vec.size() << ")\n";
        for (const auto& f : vec) {
            std::cout << "   " << f.filename().string() << "\n";
        }
    }

    if (!apply) {
        std::cout << "\nЭто предпросмотр. Для реального переноса запустите с --apply\n";
        return 0;
    }

    // Предупреждение и резервная копия списка операций
    std::cout << "\nВНИМАНИЕ: файлы будут перемещены по подпапкам. Продолжаем...\n";

    // Лог операций (резервная копия — что и куда перенесено)
    fs::path log_path = root / ("sorter_log_" + std::to_string(std::time(nullptr)) + ".txt");
    std::ofstream log(log_path);

    int moved = 0, skipped = 0;

    for (auto& [cat, vec] : groups) {
        fs::path dir = root / cat;
        std::error_code ec;
        fs::create_directories(dir, ec);
        if (ec) {
            std::cerr << "Не удалось создать папку " << dir << ": " << ec.message() << "\n";
            ++skipped;
            continue;
        }

        for (const auto& f : vec) {
            fs::path target = unique_target(dir, f.filename().string());
            std::error_code move_ec;
            fs::rename(f, target, move_ec);

            if (move_ec) {
                // Если rename не сработал (например, разные диски), пробуем copy+remove
                std::error_code copy_ec;
                fs::copy_file(f, target, fs::copy_options::skip_existing, copy_ec);
                if (!copy_ec) {
                    fs::remove(f, move_ec);
                }
            }

            if (!move_ec) {
                log << f.filename().string() << " -> " << target.string() << "\n";
                ++moved;
            } else {
                std::cerr << "Пропущен (занят/нет прав): " << f << "\n";
                ++skipped;
            }
        }
    }

    log.close();

    std::cout << "Готово. Перенесено: " << moved << ", пропущено: " << skipped << "\n";
    std::cout << "Лог операций: " << log_path.string() << "\n";
    return 0;
}