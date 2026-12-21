#include "ui/launcher_language.h"

#include <atomic>
#include <utility>

namespace lightcap::ui {
namespace {

struct Translation {
  std::string_view english;
  std::string_view german;
  std::string_view russian;
};

constexpr Translation kTranslations[] = {
    {"Rejoin", "Neu beitreten", "Переподключиться"},
    {"Set a custom frame rate here", "Hier eine eigene Bildrate festlegen",
     "Задайте здесь собственную частоту кадров"},
    {"Quick settings", "Schnelleinstellungen", "Быстрые настройки"},
    {"Cancel", "Abbrechen", "Отмена"},
    {"Done", "Fertig", "Готово"},
    {"Pick up to {n} to show on Home.",
     "Wähle bis zu {n} für die Startseite aus.",
     "Выберите до {n} настроек для главной страницы."},
    {"Reset", "Zurücksetzen", "Сбросить"},
    {"Go back to the default four",
     "Zu den vier Standardeinstellungen zurückkehren",
     "Вернуть четыре настройки по умолчанию"},
    {"Lightcap is running", "Lightcap läuft", "Lightcap запущен"},
    {"Ready · Roblox ", "Bereit · Roblox ", "Готово · Roblox "},
    {"Roblox downloads when you play",
     "Roblox wird beim Spielen heruntergeladen",
     "Roblox загрузится при запуске игры"},
    {"No servers yet", "Noch keine Server", "Серверов пока нет"},
    {"Servers you join show up here, so you can go back to them.",
     "Server, denen du beitrittst, erscheinen hier, damit du zurückkehren "
     "kannst.",
     "Серверы, к которым вы подключаетесь, появятся здесь, чтобы вы могли "
     "вернуться."},
    {"Roblox, running natively on Linux",
     "Roblox, nativ unter Linux ausgeführt",
     "Roblox, работающий нативно в Linux"},
    {"QUICK SETTINGS", "SCHNELLEINSTELLUNGEN", "БЫСТРЫЕ НАСТРОЙКИ"},
    {"Edit", "Bearbeiten", "Изменить"},
    {"Choose the quick settings", "Schnelleinstellungen auswählen",
     "Выберите быстрые настройки"},
    {"Jump back in", "Weiterspielen", "Продолжить игру"},
    {"All servers", "Alle Server", "Все серверы"},
    {"Could not clear the history",
     "Der Verlauf konnte nicht gelöscht werden",
     "Не удалось очистить историю"},
    {"Cleared the server history", "Serververlauf gelöscht",
     "История серверов очищена"},
    {"Clear server history?", "Serververlauf löschen?",
     "Очистить историю серверов?"},
    {"Lightcap forgets every server in the list, with the codes of private "
     "servers.",
     "Lightcap vergisst jeden Server in der Liste, samt den Codes privater "
     "Server.",
     "Lightcap удалит все серверы из списка вместе с кодами приватных "
     "серверов."},
    {"Clear", "Löschen", "Очистить"},
    {"Server history is off", "Serververlauf ist aus",
     "История серверов отключена"},
    {"Turn it on in Advanced to keep the servers you join.",
     "Aktiviere ihn unter Erweitert, um beigetretene Server zu behalten.",
     "Включите её в разделе «Дополнительно», чтобы сохранять серверы."},
    {"Servers you join are listed here, so you can go back to them.",
     "Server, denen du beitrittst, werden hier aufgeführt, damit du "
     "zurückkehren kannst.",
     "Серверы, к которым вы подключаетесь, перечисляются здесь, чтобы вы "
     "могли вернуться."},
    {"Join a game by ID or roblox.com link",
     "Spiel per ID oder roblox.com-Link beitreten",
     "Войти в игру по ID или ссылке roblox.com"},
    {"Join a game", "Einem Spiel beitreten", "Войти в игру"},
    {"Join", "Beitreten", "Войти"},
    {"Rejoin takes you back to the same server while it is still running.",
     "Mit Neu beitreten kehrst du zum selben Server zurück, solange er läuft.",
     "Переподключение вернёт вас на тот же сервер, пока он ещё работает."},
    {"Clear history", "Verlauf löschen", "Очистить историю"},
    {"Skip launcher", "Launcher überspringen", "Пропустить лаунчер"},
    {"Open Roblox directly next time",
     "Roblox beim nächsten Mal direkt öffnen",
     "В следующий раз открывать Roblox напрямую"},
    {"Play", "Spielen", "Играть"},
    {"Lightcap is already running", "Lightcap läuft bereits",
     "Lightcap уже запущен"},
    {"Today", "Heute", "Сегодня"},
    {"Yesterday", "Gestern", "Вчера"},
    {"Place ", "Ort ", "Место "},
    {"Public", "Öffentlich", "Публичный"},
    {"Reserved", "Reserviert", "Зарезервированный"},
    {"Private", "Privat", "Приватный"},
    {"Just now", "Gerade eben", "Только что"},
    {"Home", "Start", "Главная"},
    {"Servers", "Server", "Серверы"},
    {"Graphics", "Grafik", "Графика"},
    {"Input", "Eingabe", "Управление"},
    {"Appearance", "Darstellung", "Оформление"},
    {"Sounds", "Töne", "Звуки"},
    {"Files", "Dateien", "Файлы"},
    {"Performance", "Leistung", "Производительность"},
    {"Audio", "Audio", "Аудио"},
    {"Network", "Netzwerk", "Сеть"},
    {"Plugins", "Erweiterungen", "Плагины"},
    {"System info", "Systeminfo", "Информация о системе"},
    {"Advanced", "Erweitert", "Дополнительно"},
    {"About", "Über", "О программе"},
    {"Customize", "Anpassen", "Настройка"},
    {"Display & input", "Anzeige & Eingabe", "Экран и управление"},
    {"Integrations", "Integrationen", "Интеграции"},
    {"Other", "Sonstiges", "Прочее"},
    {"Language", "Sprache", "Язык"},
    {"Language of the launcher and its Home and Servers pages. Applies next "
     "time the launcher opens.",
     "Sprache des Launchers und seiner Seiten Start und Server. Gilt beim "
     "nächsten Öffnen des Launchers.",
     "Язык лаунчера и его страниц «Главная» и «Серверы». Применяется при "
     "следующем открытии лаунчера."},
    {"Launcher", "Launcher", "Лаунчер"},
};

std::atomic<LauncherLanguage> g_language{LauncherLanguage::kEnglish};

}  // namespace

bool ParseLauncherLanguage(std::string_view value, LauncherLanguage* language) {
  if (language == nullptr) return false;
  if (value.empty() || value == "en" || value == "English") {
    *language = LauncherLanguage::kEnglish;
    return true;
  }
  if (value == "de" || value == "Deutsch") {
    *language = LauncherLanguage::kGerman;
    return true;
  }
  if (value == "ru" || value == "Русский") {
    *language = LauncherLanguage::kRussian;
    return true;
  }
  return false;
}

std::string_view LauncherLanguageName(LauncherLanguage language) {
  switch (language) {
    case LauncherLanguage::kEnglish:
      return "en";
    case LauncherLanguage::kGerman:
      return "de";
    case LauncherLanguage::kRussian:
      return "ru";
  }
  return "en";
}

std::string LauncherLanguageInUse(std::string_view saved, const char* variable) {
  const std::string_view value =
      variable != nullptr ? std::string_view(variable) : saved;
  LauncherLanguage language = LauncherLanguage::kEnglish;
  if (!ParseLauncherLanguage(value, &language)) {
    return "en";
  }
  return std::string(LauncherLanguageName(language));
}

LauncherLanguage CurrentLauncherLanguage() {
  return g_language.load(std::memory_order_relaxed);
}

void SetLauncherLanguage(LauncherLanguage language) {
  g_language.store(language, std::memory_order_relaxed);
}

void SetLauncherLanguageFromValue(std::string_view value) {
  LauncherLanguage language = LauncherLanguage::kEnglish;
  if (!ParseLauncherLanguage(value, &language)) {
    language = LauncherLanguage::kEnglish;
  }
  SetLauncherLanguage(language);
}

std::string_view TranslateLauncherText(std::string_view english) {
  const LauncherLanguage language = CurrentLauncherLanguage();
  if (language == LauncherLanguage::kEnglish) return english;
  for (const Translation& entry : kTranslations) {
    if (entry.english == english) {
      return language == LauncherLanguage::kGerman ? entry.german
                                                   : entry.russian;
    }
  }
  return english;
}

std::string FormatElapsedAgo(long count, ElapsedUnit unit) {
  const LauncherLanguage language = CurrentLauncherLanguage();
  const std::string number = std::to_string(count);
  if (language == LauncherLanguage::kGerman) {
    const char* word =
        unit == ElapsedUnit::kMinute
            ? (count == 1 ? "Minute" : "Minuten")
            : (count == 1 ? "Stunde" : "Stunden");
    return "vor " + number + " " + word;
  }
  if (language == LauncherLanguage::kRussian) {
    const long mod10 = count % 10;
    const long mod100 = count % 100;
    const bool one = mod10 == 1 && mod100 != 11;
    const bool few = mod10 >= 2 && mod10 <= 4 && !(mod100 >= 12 && mod100 <= 14);
    const char* word = nullptr;
    if (unit == ElapsedUnit::kMinute) {
      word = one ? "минуту" : few ? "минуты" : "минут";
    } else {
      word = one ? "час" : few ? "часа" : "часов";
    }
    return number + " " + word + " назад";
  }
  const char* word =
      unit == ElapsedUnit::kMinute ? (count == 1 ? "minute" : "minutes")
                                   : (count == 1 ? "hour" : "hours");
  return number + " " + word + " ago";
}

}  // namespace lightcap::ui
