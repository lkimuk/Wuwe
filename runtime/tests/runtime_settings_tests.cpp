#include "runtime_settings.hpp"
#include "service_settings.hpp"
#include "runtime_controller.hpp"
#include "runtime_skills.hpp"
#include <QGuiApplication>
#include <QElapsedTimer>
#include <QKeyEvent>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QTemporaryDir>
#include <QFile>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QEventLoop>
#include <stdexcept>

using namespace wuwe::runtime;

int main(int argc, char** argv) try {
  QGuiApplication app(argc, argv);
  QTemporaryDir dir;
  auto check = [](bool ok, const char* why) { if (!ok) throw std::runtime_error(why); };
  check(dir.isValid(), "temporary directory");
  for (const auto* name : {"WUWE_RUNTIME_PROVIDER", "WUWE_RUNTIME_MODEL", "WUWE_RUNTIME_BASE_URL"})
    qunsetenv(name);
  qputenv("WUWE_RUNTIME_API_KEY", "synthetic-key");
  desktop_settings settings(dir.path());
  check(!settings.managed() && !settings.issue().isEmpty(), "first launch");
  for (auto bad : {"", "http://example.org", "https://user:pass@example.org", "https://host/?key=x",
                   "https://host/#token", "file:///tmp", "http://localhost.example.org"})
    check(!settings.save("OpenAICompatible", "example", bad).isEmpty(), "invalid endpoint accepted");
  check(!settings.save("OpenAI", "m", "https://other.example").isEmpty(), "fixed endpoint overridden");
  check(settings.save("OpenAICompatible", "example", "http://127.0.0.1:18080").isEmpty() &&
    settings.current().provider == "OpenAICompatible" && settings.issue().isEmpty(), "first profile not applied");
  QFile file(dir.filePath("provider.json"));
  check(file.open(QIODevice::ReadOnly) && !file.readAll().contains("synthetic-key"), "key in profile");
  file.close();
  qunsetenv("WUWE_RUNTIME_API_KEY");
  qputenv("OPENAI_API_KEY", "wrong-provider");
  desktop_settings missing(dir.path());
  check(missing.issue().contains("WUWE_RUNTIME_API_KEY"), "wrong key fallback");
  qputenv("WUWE_RUNTIME_BASE_URL", "https://new.example");
  desktop_settings partial(dir.path());
  check(partial.managed() && !partial.issue().isEmpty() && !partial.save("Ollama", "x", {}).isEmpty(),
    "environment mixed with disk");
  qunsetenv("WUWE_RUNTIME_BASE_URL");
  check(file.open(QIODevice::WriteOnly) && file.write("{broken") == 7, "corrupt fixture");
  file.close();
  desktop_settings repair(dir.path());
  check(!repair.issue().isEmpty(), "corrupt settings accepted");
  auto sessions = std::make_shared<session_manager>(std::make_shared<file_session_store>(dir.filePath("sessions")));
  controller ui({}, sessions);
  service_settings services(dir.path());
  skill_manager skills(dir.path());
  QQmlApplicationEngine engine;
  engine.rootContext()->setContextProperty("desktopSkills", &skills);
  engine.rootContext()->setContextProperty("serviceSettings", &services);
  engine.rootContext()->setContextProperty("runtime", &ui);
  engine.rootContext()->setContextProperty("extensionPanels", QVariantList{});
  engine.rootContext()->setContextProperty("desktopLayoutUrl", QUrl::fromLocalFile(dir.filePath("desktop.ini")));
  engine.rootContext()->setContextProperty("desktopSettings", &repair);
  engine.load(QUrl::fromLocalFile(QString::fromLocal8Bit(argv[1])));
  check(!engine.rootObjects().isEmpty(), "settings shell");
  auto control = [&](const char* name) {
    auto* item = engine.rootObjects().first()->findChild<QObject*>(name);
    check(item != nullptr, "settings control missing");
    return item;
  };
  auto* header = control("windowTitleBar");
  auto* menuButton = control("titleMenuButton");
  auto* appMenu = control("appMenuBar");
  auto* pane = control("historyPane");
  auto* sidebarHeader = control("sidebarHeader");
  auto* toggle = control("toggleHistory");
  auto* title = control("desktopTitle");
  check(header->property("height").toInt() == 32 && pane->property("y").toInt() == 0 &&
    header->property("x") == pane->property("width") &&
    pane->findChild<QObject*>("sidebarHeader") == sidebarHeader &&
    sidebarHeader->findChild<QObject*>("titleMenuButton") == menuButton &&
    sidebarHeader->findChild<QObject*>("toggleHistory") == toggle &&
    sidebarHeader->findChild<QObject*>("desktopTitle") == title &&
    title->property("text") == engine.rootObjects().first()->property("title") &&
    control("titleDragArea")->property("width").toInt() > 0, "missing window chrome");
  check(menuButton->property("symbol") == "menu" && !appMenu->property("visible").toBool() &&
    QMetaObject::invokeMethod(menuButton, "clicked") && appMenu->property("visible").toBool() &&
    appMenu->property("count").toInt() == 2, "title menu unavailable");
  QCoreApplication::processEvents();
  auto* menu = control("fileMenu");
  check(QMetaObject::invokeMethod(menu, "open") && menu->property("visible").toBool(), "file menu unavailable");
  QMetaObject::invokeMethod(menu, "dismiss");
  check(!appMenu->property("visible").toBool(), "title menu stayed open after dismissal");
  QCoreApplication::processEvents();
  check(control("preferencesMenu")->property("count").toInt() == 4 &&
    control("themeMenu")->property("count").toInt() == 3 &&
    control("languageMenu")->property("count").toInt() == 3, "incomplete preferences hierarchy");
  auto* window = engine.rootObjects().first();
  const auto oldTheme = window->property("themeMode");
  const auto oldLanguage = window->property("languageMode");
  for (auto* name : {"lightTheme", "darkTheme", "systemTheme", "englishLanguage", "chineseLanguage", "systemLanguage"}) {
    auto* action = control(name);
    check(QMetaObject::invokeMethod(action, "trigger") && action->property("checked").toBool(),
      "preference selection not checked");
  }
  check(window->property("themeMode") == "system" && window->property("languageMode") == "system",
    "system preference not applied");
  window->setProperty("themeMode", oldTheme);
  window->setProperty("languageMode", oldLanguage);
  auto* preferences = control("preferencesDialog");
  check(QMetaObject::invokeMethod(control("preferencesAction"), "trigger") &&
    preferences->property("visible").toBool(), "File preferences action");
  QMetaObject::invokeMethod(preferences, "close");
  QCoreApplication::processEvents();
  auto* composer = control("agentComposer");
  check(composer->property("height").toInt() == 130 && !control("sendMessage")->property("enabled").toBool(),
    "first-run composer");
  const auto width = composer->property("width").toInt();
  auto toggleAndWait = [&](int targetWidth) {
    check(QMetaObject::invokeMethod(toggle, "clicked"), "sidebar toggle unavailable");
    QElapsedTimer elapsed;
    elapsed.start();
    while (pane->property("width").toInt() != targetWidth && elapsed.elapsed() < 2000)
      QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    check(pane->property("width").toInt() == targetWidth && header->property("x").toInt() == targetWidth,
      "sidebar and window controls did not resize together");
  };
  const auto expandedWidth = pane->property("width").toInt();
  toggleAndWait(56);
  check(!title->property("visible").toBool() && toggle->property("x") == menuButton->property("x") &&
    toggle->property("y").toInt() >= menuButton->property("height").toInt() &&
    composer->property("width").toInt() != width, "collapsed sidebar did not stack controls");
  toggleAndWait(expandedWidth);
  check(title->property("visible").toBool() && toggle->property("y") == menuButton->property("y") &&
    toggle->property("x").toInt() > title->property("x").toInt(), "sidebar header did not expand");
  auto* prompt = control("agentPrompt");
  check(QMetaObject::invokeMethod(window, "requestActivate") && QMetaObject::invokeMethod(composer, "focusPrompt"),
    "Cannot focus composer");
  QCoreApplication::processEvents();
  check(prompt->property("activeFocus").toBool(), "Main window did not regain input focus after closing settings");
  ui.setDraftPrompt("/model");
  QCoreApplication::processEvents();
  check(control("skillSuggestions")->property("visible").toBool(), "Model shortcut missing");
  QKeyEvent chooseModel(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
  QCoreApplication::sendEvent(prompt, &chooseModel);
  QCoreApplication::processEvents();
  check(preferences->property("visible").toBool() && ui.draftPrompt().isEmpty() && !ui.running(),
    "Model shortcut did not open settings on first run");
  QMetaObject::invokeMethod(preferences, "close");
  QCoreApplication::processEvents();
  check(QMetaObject::invokeMethod(control("chatModelSelectorTrigger"), "clicked"), "open model settings");
  QCoreApplication::processEvents();
  check(preferences->property("width").toInt() >= 780 && control("settingsNavigation") &&
    control("modelProfilesList")->property("count").toInt() == 0, "missing model settings page");
  auto* hints = control("promptSuggestionsCheckBox");
  check(hints->property("checked").toBool() && repair.promptSuggestionsEnabled(), "suggestions default");
  check(QMetaObject::invokeMethod(hints, "click") && !repair.promptSuggestionsEnabled() &&
    !desktop_settings(dir.path()).promptSuggestionsEnabled(), "suggestion preference did not persist");
  check(repair.setPromptSuggestionsEnabled(true).isEmpty() && hints->property("checked").toBool(),
    "suggestions not re-enabled");
  auto* nav = control("settingsNavigation");
  check(nav->property("count").toInt() == 5, "settings categories");
  nav->setProperty("currentIndex", 3);
  QCoreApplication::processEvents();
  auto* library = control("openSkillLibrary");
  check(library->property("visible").toBool() && library->property("enabled").toBool() &&
    QMetaObject::invokeMethod(library, "clicked") && control("skillsWindow")->property("visible").toBool(),
    "Skills unavailable in settings without a configured model");
  QMetaObject::invokeMethod(control("skillsWindow"), "close");
  QCoreApplication::processEvents();
  check(preferences->property("visible").toBool() && library->property("visible").toBool(),
    "Closing skills did not return to settings");
  nav->setProperty("currentIndex", 1);
  QCoreApplication::processEvents();
  check(control("embeddingModel")->property("visible").toBool(), "knowledge page");
  check(control("importKnowledge")->property("enabled").toBool() &&
    !control("clearKnowledge")->property("visible").toBool(), "initial import state");
  control("embeddingModel")->setProperty("text", "test-embedding");
  check(!control("importKnowledge")->property("enabled").toBool(), "unsaved import allowed");
  QMetaObject::invokeMethod(control("saveKnowledge"), "clicked");
  check(services.knowledge().value("model") == "test-embedding", "knowledge form save");
  nav->setProperty("currentIndex", 2);
  QCoreApplication::processEvents();
  check(control("addMcpServer")->property("visible").toBool(), "MCP page");
  QMetaObject::invokeMethod(control("addMcpServer"), "clicked");
  control("mcpName")->setProperty("text", "test");
  control("mcpCommand")->setProperty("text", "not-a-real-program");
  QMetaObject::invokeMethod(control("saveMcpServer"), "clicked");
  QCoreApplication::processEvents();
  check(services.mcpServers().size() == 1 && !services.mcpServers()[0].toMap()["enabled"].toBool(), "MCP form save");
  nav->setProperty("currentIndex", 0);
  check(QMetaObject::invokeMethod(control("newModelButton"), "clicked"), "new model");
  QCoreApplication::processEvents();
  control("modelProfileName")->setProperty("text", "Loopback");
  check(control("providerPicker")->property("currentText") == "Ollama", "initial provider");
  auto* picker = control("providerPicker");
  auto choose = [&](const QString& id) {
    const int index = repair.providers().indexOf(id);
    check(index >= 0 && picker->setProperty("currentIndex", index), "provider index");
    check(QMetaObject::invokeMethod(picker, "activated", Q_ARG(int, index)), "provider activation");
  };
  choose("OpenAICompatible");
  auto* keyInput = control("profileApiKey");
  check(keyInput->property("visible").toBool() && keyInput->property("echoMode").toInt() == 2, "missing masked key");
  control("profileEndpoint")->setProperty("text", "http://127.0.0.1:18080");
  control("modelName")->setProperty("text", "chat-test");
  control("analysisModel")->setProperty("text", "analysis-test");
  keyInput->setProperty("text", "synthetic-draft");
  choose("OpenAI");
  check(keyInput->property("text").toString().isEmpty() && control("requireApiKey")->property("checked").toBool() &&
    control("profileEndpoint")->property("text") == "https://api.openai.com", "provider defaults or leaked key");
  choose("OpenAICompatible");
  check(control("modelName")->property("text") == "chat-test" && control("analysisModel")->property("text") == "analysis-test" &&
    control("profileEndpoint")->property("text") == "http://127.0.0.1:18080" && keyInput->property("text").toString().isEmpty(), "draft isolation");
  choose("Ollama");
  control("modelName")->setProperty("text", "test-model");
  check(QMetaObject::invokeMethod(control("saveSettings"), "clicked") && repair.issue().isEmpty() &&
    window->property("configured").toBool() && window->property("modelLabel") == "test-model", "saved model not shown immediately");
  desktop_settings reopened(dir.path());
  check(reopened.issue().isEmpty() && reopened.model() == "test-model" && reopened.provider() == "Ollama",
    "profile did not survive restart");
  check(reopened.modelProfiles().size() == 1 && !reopened.selectedModelProfileId().isEmpty(), "missing selected profile");
  const auto first = reopened.selectedModelProfileId();
  check(!reopened.saveModelProfile({}, "loopback", "Ollama", "x", {}).isEmpty(), "duplicate name");
  check(reopened.saveModelProfile({}, "Local", "Ollama", "second", {}).isEmpty() && reopened.model() == "test-model",
    "unselected profile changed active Host");
  const auto second = reopened.modelProfiles().last().toMap()["id"].toString();
  check(reopened.selectModelProfile(second).isEmpty() && reopened.model() == "second", "selection");
  check(reopened.saveModelProfile(second, "Renamed", "Ollama", "updated", {}).isEmpty(), "edit");
  desktop_settings selected(dir.path());
  check(selected.model() == "updated" && selected.modelProfiles().size() == 2, "selected profile persisted");
  check(selected.deleteModelProfile(second).isEmpty() && selected.model().isEmpty() && !selected.issue().isEmpty(), "delete");
  desktop_settings deleted(dir.path());
  check(deleted.selectedModelProfileId().isEmpty() && deleted.model().isEmpty() &&
    deleted.selectModelProfile(first).isEmpty(), "implicit fallback after delete");
  check(file.open(QIODevice::WriteOnly), "legacy file");
  file.write(R"({"version":1,"provider":"Ollama","model":"legacy","endpoint":""})");
  file.close();
  desktop_settings legacy(dir.path());
  check(legacy.model() == "legacy" && legacy.modelProfiles().size() == 1 &&
    legacy.saveModelProfile({}, "Extra", "Ollama", "extra", {}).isEmpty(), "legacy import");
  desktop_settings upgraded(dir.path());
  check(upgraded.model() == "legacy" && upgraded.modelProfiles().size() == 2, "legacy migration");
  QTcpServer server;
  check(server.listen(QHostAddress::LocalHost), "loopback server");
  qputenv("NO_PROXY", "127.0.0.1");
  const auto endpoint = QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort());
  check(upgraded.saveModelProfile({}, "Discovery", "Ollama", "local", endpoint).isEmpty(), "test profile");
  bool safeRequest = false;
  int catalogRequests = 0;
  bool authorized = false;
  QObject::connect(&server, &QTcpServer::newConnection, &server, [&] {
    auto* socket = server.nextPendingConnection();
    QObject::connect(socket, &QTcpSocket::readyRead, socket, [&, socket] {
      const auto request = socket->peek(8192);
      if (!request.contains("\r\n\r\n")) return;
      socket->readAll();
      safeRequest = request.startsWith("GET /api/tags ") && !request.toLower().contains("authorization:");
      QByteArray data = R"({"models":[{"name":"local"}]})";
      if (request.startsWith("GET /v1/models ")) {
        ++catalogRequests;
        authorized = request.contains("Authorization: Bearer synthetic-catalog\r\n");
        data = R"({"data":[{"id":"chat-beta","context_window":1048576,"max_output_tokens":4096},{"id":"chat-alpha","context_length":32768},{"id":"text-embedding-3-small"}]})";
      }
      socket->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: "
        + QByteArray::number(data.size()) + "\r\n\r\n" + data);
      socket->disconnectFromHost();
    });
  });
  bool success = false;
  QEventLoop wait;
  QObject::connect(&upgraded, &desktop_settings::connectionTested, &wait, [&](bool ok, const QString&) {
    success = ok;
    wait.quit();
  });
  QTimer::singleShot(12000, &wait, &QEventLoop::quit);
  upgraded.testConnection(upgraded.modelProfiles().last().toMap()["id"].toString());
  wait.exec();
  check(safeRequest && success && !upgraded.testing(), "explicit connection test failed");
  QVariantMap fields{{"provider", "OpenAICompatible"}, {"endpoint", endpoint}, {"model", "main"},
    {"analysisModel", "analysis"}, {"requireKey", false}};
  auto gateway = fields;
  gateway["provider"] = "OpenAI";
  gateway["requireKey"] = true;
  gateway["useEnvironment"] = true;
  check(!upgraded.saveConnection({}, "Unsafe override", gateway, {}).isEmpty(), "preset environment key leaked to override");
  gateway["requireKey"] = false;
  gateway["useEnvironment"] = false;
  check(upgraded.saveConnection({}, "Gateway", gateway, {}).isEmpty(), "explicit gateway");
  gateway["analysisModel"] = "text-embedding-3-small";
  check(!upgraded.saveConnection({}, "Invalid analysis", gateway, {}).isEmpty(), "non-chat analysis accepted");
  qputenv("WUWE_RUNTIME_API_KEY", "unrelated-env-key");
  check(upgraded.saveConnection({}, "Public", fields, {}).isEmpty(), "no-key gateway");
  const auto publicId = upgraded.modelProfiles().last().toMap()["id"].toString();
  check(upgraded.selectModelProfile(publicId).isEmpty(), "select gateway");
  desktop_settings publicProfile(dir.path());
  check(publicProfile.issue().isEmpty() && publicProfile.current().resolveKey().isEmpty() &&
    publicProfile.current().analysisModel == "analysis", "optional key or analysis model lost");
  fields["requireKey"] = true;
  check(!publicProfile.saveConnection(publicId, "Public", fields, {}).isEmpty(), "missing required key");
#ifdef Q_OS_WIN
  check(publicProfile.saveConnection(publicId, "Private", fields, "synthetic-dpapi").isEmpty(), "DPAPI save");
  check(file.open(QIODevice::ReadOnly) && !file.readAll().contains("synthetic-dpapi"), "plaintext persisted");
  file.close();
  desktop_settings privateProfile(dir.path());
  const auto exposed = privateProfile.modelProfiles().last().toMap();
  check(privateProfile.current().resolveKey() == "synthetic-dpapi" && exposed.value("hasKey").toBool() &&
    !exposed.contains("protectedKey") && !exposed.contains("apiKey"), "credential boundary");
  check(privateProfile.saveConnection(publicId, "Renamed private", fields, {}).isEmpty() && privateProfile.current().resolveKey() == "synthetic-dpapi", "rename lost secret");
  fields["endpoint"] = endpoint + "/other";
  check(!privateProfile.saveConnection(publicId, "Other", fields, {}).isEmpty(), "key reused at different endpoint");
  fields["endpoint"] = endpoint;
  fields["clearKey"] = true;
  fields["requireKey"] = false;
  check(privateProfile.saveConnection(publicId, "Public", fields, {}).isEmpty() &&
    desktop_settings(dir.path()).current().resolveKey().isEmpty(), "secret removal");
#endif
  QStringList ids;
  QEventLoop catalogWait;
  QObject::connect(&upgraded, &desktop_settings::modelsDiscovered, &catalogWait, [&](const QStringList& models, const QString&) {
    ids = models;
    catalogWait.quit();
  });
  QTimer::singleShot(12000, &catalogWait, &QEventLoop::quit);
  upgraded.discoverModels({}, {{"provider", "Ollama"}, {"endpoint", endpoint}}, {});
  catalogWait.exec();
  check(ids == QStringList{"local"} && safeRequest, "draft discovery");
  QMetaObject::invokeMethod(control("newModelButton"), "clicked");
  choose("OpenAICompatible");
  auto* address = control("profileEndpoint");
  address->setProperty("text", "http://models.invalid/v1");
  QMetaObject::invokeMethod(address, "textEdited");
  QMetaObject::invokeMethod(address, "editingFinished");
  auto* form = control("modelProfileConnection");
  check(form->property("addressProblem").toString().isEmpty() && form->property("remoteHttp").toBool() &&
    !form->property("canUseEnvironment").toBool(), "remote HTTP model address rejected or environment exposed");
  check(!services.saveKnowledgeSettings("http://models.invalid", "demo", false, {}).isEmpty() &&
    !services.saveMcpServer({}, {{"type", "http"}, {"id", "remote"}, {"url", "http://models.invalid"}}).isEmpty(),
    "model compatibility must not relax other services");
  address->setProperty("text", endpoint + "/v1/chat/completions");
  QMetaObject::invokeMethod(address, "textEdited");
  QMetaObject::invokeMethod(address, "editingFinished");
  control("requireApiKey")->setProperty("checked", true);
  QEventLoop automatic;
  QObject::connect(&repair, &desktop_settings::modelsDiscovered, &automatic, &QEventLoop::quit);
  QTimer::singleShot(5000, &automatic, &QEventLoop::quit);
  // No refresh, save, Enter or focus change: input alone must fetch the catalog.
  QMetaObject::invokeMethod(keyInput, "forceActiveFocus");
  for (const QChar ch : QStringLiteral("synthetic-catalog")) {
    QKeyEvent press(QEvent::KeyPress, ch.toUpper().unicode(), Qt::NoModifier, QString(ch));
    QCoreApplication::sendEvent(keyInput, &press);
  }
  automatic.exec();
  check(authorized && catalogRequests == 1, "key input did not automatically discover models exactly once");
  QCoreApplication::processEvents();
  // Startup detection and picker changes use one connection-scoped metadata cache.
  QTemporaryDir autoDir;
  desktop_settings detected(autoDir.path());
  check(detected.saveConnection({}, "Auto", {{"provider", "OpenAICompatible"}, {"endpoint", endpoint},
    {"model", "chat-alpha"}, {"requireKey", false}}, {}).isEmpty(), "auto model fixture");
  provider_settings mixed{"OpenAICompatible", "deepseek-v4-pro", endpoint, "gpt-4o-mini"};
  check(mixed.contextWindow().tokens == 128000, "analysis model limit ignored");
  mixed.analysisModel = "unknown-analysis";
  check(!mixed.contextWindow().tokens && mixed.contextWindow({{"deepseek-v4-pro", {}, 8192}}).tokens == 8192,
    "unknown analysis model raised a smaller known limit");
  const auto priorCatalogRequests = catalogRequests;
  QEventLoop autoWait;
  QObject::connect(&detected, &desktop_settings::chatCatalogChanged, &autoWait, [&] {
    if (!detected.loadingChatModels()) autoWait.quit();
  });
  QTimer::singleShot(5000, &autoWait, &QEventLoop::quit);
  detected.detectModelWindow();
  if (detected.loadingChatModels()) autoWait.exec();
  check(detected.modelWindow().tokens == 32768 && detected.modelWindow().source == wuwe::llm_window_source::catalog,
    "startup did not read model metadata");
  check(detected.selectChatModel(detected.selectedModelProfileId(), "chat-beta").isEmpty(), "switch model");
  detected.detectModelWindow();
  check(detected.modelWindow().tokens == 1048576 && detected.modelWindow().max_output_tokens == 4096 &&
    !detected.loadingChatModels() && catalogRequests == priorCatalogRequests + 1, "model switch ignored cached capacity");
  check(detected.saveModelProfile({}, "Other", "Ollama", "chat-beta", endpoint).isEmpty() &&
    detected.selectModelProfile(detected.modelProfiles().last().toMap()["id"].toString()).isEmpty() &&
    !detected.modelWindow().tokens, "capacity leaked to another connection");
  auto* models = control("modelPicker");
  auto* analysis = control("analysisPicker");
  check(models->property("visible").toBool() && models->property("count").toInt() == 2 &&
    analysis->property("count").toInt() == 3, "catalog choices");
  QMetaObject::invokeMethod(models, "activated", Q_ARG(int, 0));
  QMetaObject::invokeMethod(analysis, "activated", Q_ARG(int, 2));
  check(control("modelName")->property("text") == "chat-alpha" && control("analysisModel")->property("text") == "chat-beta", "catalog selection");
  QMetaObject::invokeMethod(control("modelProfileWindow"), "close");
  QMetaObject::invokeMethod(preferences, "close");
  check(repair.saveModelProfile(first, "Loopback", "Ollama", "saved-default", endpoint).isEmpty(), "picker fixture");
  auto click = [&](const char* name) {
    check(QMetaObject::invokeMethod(control(name), "clicked"), "picker click");
    QCoreApplication::processEvents();
  };
  click("chatModelSelectorTrigger");
  check(control("chatSelectionPopup")->property("visible").toBool() && !preferences->property("visible").toBool(),
    "trigger opened settings instead of selection card");
  click("chatModelSelectorButton");
  QEventLoop pickerWait;
  QObject::connect(&repair, &desktop_settings::chatCatalogChanged, &pickerWait, &QEventLoop::quit);
  QTimer::singleShot(5000, &pickerWait, &QEventLoop::quit);
  if (repair.loadingChatModels()) pickerWait.exec();
  QCoreApplication::processEvents();
  check(control("chatModelPopup")->property("visible").toBool() && repair.chatModels() == QStringList{"local"} &&
    control("chatModelList")->property("count").toInt() == 1, "catalog included stale model");
  check(QMetaObject::invokeMethod(control("chatModelSelector"), "modelActivated", Q_ARG(QVariant, QVariant(0))), "choose model");
  check(repair.model() == "local" && repair.modelProfiles().first().toMap()["model"] == "saved-default" &&
    desktop_settings(dir.path()).model() == "local", "model override did not persist separately");
  const auto renamed = repair.modelProfiles().first().toMap();
  check(repair.saveConnection(first, "Renamed", renamed, {}).isEmpty() && repair.model() == "local" &&
        desktop_settings(dir.path()).model() == "local", "renaming reset the chat model override");
  QMetaObject::invokeMethod(control("chatModelPopup"), "close");
  check(repair.saveModelProfile({}, "Second", "Ollama", "beta", endpoint).isEmpty(), "second picker fixture");
  click("chatModelSelectorTrigger");
  click("chatProfileSelector");
  check(control("chatProfilePopup")->property("visible").toBool() && control("chatProfileList")->property("count").toInt() == 2,
    "profile list");
  check(QMetaObject::invokeMethod(control("chatModelSelector"), "profileActivated", Q_ARG(QVariant, QVariant(1))) &&
    repair.model() == "beta" && repair.chatModels().isEmpty(), "profile switch retained stale catalog");
  check(!repair.selectChatModel(first, "local").isEmpty() && repair.selectModelProfile(first).isEmpty() &&
    repair.model() == "local", "wrong profile override");
  check(repair.saveModelProfile(first, "Renamed", "Ollama", "new-default", endpoint).isEmpty() &&
    repair.model() == "new-default" && !repair.modelProfiles().first().toMap().contains("chatModel"),
    "changing the default model retained a stale override");
#ifdef Q_OS_WIN
  QTemporaryDir remoteDir;
  check(remoteDir.isValid(), "isolated HTTP profile");
  desktop_settings remote(remoteDir.path());
  QVariantMap remoteFields{{"provider", "OpenAICompatible"}, {"endpoint", "http://models.invalid"},
    {"model", "chat"}, {"requireKey", true}, {"useEnvironment", false}};
  check(remote.saveConnection({}, "Remote", remoteFields, "synthetic-key").isEmpty(), "HTTP profile save");
  desktop_settings restored(remoteDir.path());
  check(restored.issue().isEmpty() && restored.current().resolveKey() == "synthetic-key" &&
    restored.current().endpoint == "http://models.invalid", "HTTP profile reload");
  remoteFields["useEnvironment"] = true;
  check(!remote.saveConnection({}, "Environment", remoteFields, {}).isEmpty(), "implicit HTTP environment key");
#endif
  return 0;
} catch (const std::exception& error) {
  qCritical("Settings test failed: %s", error.what());
  return 1;
}
