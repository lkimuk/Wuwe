#include "runtime_controller.hpp"
#include "markdown_renderer.hpp"
#include "runtime_desktop.hpp"
#include "runtime_settings.hpp"
#include "runtime_skills.hpp"
#include "image_attachments.hpp"
#include "window_chrome.hpp"
#include <QQuickWindow>
#include <QQuickItem>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QInputMethodEvent>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QPointer>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QThread>
#include <QThreadPool>
#include <cstdlib>
#include <iostream>

using namespace wuwe::runtime;
using json = nlohmann::json;

static void check(bool condition, const char* message) {
  if (!condition)
    throw std::runtime_error(message);
}

template<class Predicate>
void until(Predicate predicate, const char* message) {
  QElapsedTimer timer;
  timer.start();
  while (!predicate()) {
    check(timer.elapsed() < 12000, message);
    QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    QThread::msleep(2);
  }
}

// Exercise the production provider, HTTP transport and streaming parser, not a mock llm_client.
class endpoint : public QTcpServer {
public:
  std::vector<json> requests;
  QPointer<QTcpSocket> stream;
  endpoint() {
    check(listen(QHostAddress::LocalHost), "Cannot bind loopback fixture");
    connect(this, &QTcpServer::newConnection, this, [this] {
      auto socket = nextPendingConnection();
      connect(socket, &QTcpSocket::readyRead, this, [this, socket, input = QByteArray()]() mutable {
        input += socket->readAll();
        const auto split = input.indexOf("\r\n\r\n");
        if (split < 0)
          return;
        int size = -1;
        for (auto header : input.left(split).split('\n'))
          if (header.toLower().startsWith("content-length:"))
            size = header.mid(15).trimmed().toInt();
        if (size < 0 || input.size() < split + 4 + size)
          return;
        requests.push_back(json::parse(input.mid(split + 4, size).toStdString()));
        stream = socket;
        socket->write(
          "HTTP/1.1 200 OK\r\nContent-Type: application/x-ndjson\r\nConnection: close\r\n\r\n");
        if (requests.back()["messages"].back().value("content", json{}) == "inspect the changes") {
          socket->write(R"({"message":{"role":"assistant","content":"","tool_calls":[{"id":"s1","function":{"name":"activate_skill","arguments":{"command":"review"}}}]},"done":true})" "\n");
          socket->disconnectFromHost();
          return;
        }
        if (requests.back()["messages"].back().value("content", json{}) == "checklist fixture") {
          socket->write(R"({"message":{"role":"assistant","content":"","tool_calls":[{"id":"p1","function":{"name":"update_plan","arguments":{"action":"start","goal":"Check both clocks","steps":["Check UTC","Compare clocks"]}}}]},"done":true})" "\n");
          socket->disconnectFromHost();
          return;
        }
        if (requests.back()["messages"].back().value("content", json{}) == "review the proposal") {
          socket->write(R"({"message":{"role":"assistant","content":"","tool_calls":[{"id":"c1","function":{"name":"request_confirmation","arguments":{"prompt":"Save both indexes?"}}}]},"done":true})" "\n");
          socket->disconnectFromHost();
          return;
        }
        if (requests.back()["messages"].back().value("content", json{}) == "review the draft") {
          socket->write(R"({"message":{"role":"assistant","content":"","tool_calls":[{"id":"f1","function":{"name":"request_feedback","arguments":{"prompt":"Is the summary accurate?"}}}]},"done":true})" "\n");
          socket->disconnectFromHost();
          return;
        }
        if (requests.back()["messages"].back().value("content", json{}) == "review the store") {
          socket->write(R"({"message":{"role":"assistant","content":"","tool_calls":[{"id":"q1","function":{"name":"ask_user_question","arguments":{"questions":[{"prompt":"Where should I save the index?","choices":["SQLite","Postgres"],"recommended":"SQLite","allowOther":true},{"prompt":"What should I call it?"}]}}}]},"done":true})" "\n");
          socket->disconnectFromHost();
          return;
        }
        if (requests.size() == 2) {
          socket->write(
            "{\"message\":{\"role\":\"assistant\",\"content\":\"part\"},\"done\":false}\n");
          return;
        }
        if (requests.back()["messages"][0]["role"] == "system" &&
            requests.back()["messages"][0]["content"].get<std::string>().find("<wuwe-next>") != std::string::npos) {
          socket->write(R"({"message":{"role":"assistant","content":"Done\n<wuw"},"done":false})" "\n");
          socket->write(R"({"message":{"role":"assistant","content":"e-next>Check the trace</wuwe-next>"},"done":true})" "\n");
        } else if (requests.size() == 3 || requests.size() >= 5)
          socket->write(
            "{\"message\":{\"role\":\"assistant\",\"content\":\"second\"},\"done\":true}\n");
        else
          socket->write(
            R"({"message":{"role":"assistant","content":"","tool_calls":[{"id":"t1","function":{"name":"local_time","arguments":{}}}]},"done":true})"
            "\n");
        socket->disconnectFromHost();
      });
    });
  }
};

// Exercise keyboard decisions through the actual window without executing tools.
static void check_approval_keys(QQuickWindow* window, controller& ui) {
  using resolution = wuwe::agent::runtime::approval_resolution;
  struct review_backend final : backend {
    void submit(run_request request, run_callback callback) override {
      wuwe::agent::host::approval_view approval;
      approval.tool_name = "fixture";
      approval.resolution = request.prompt == "resume" ? resolution::approved : resolution::pending;
      callback({ .run_id = request.run_id, .status = "waiting_for_approval", .approval = approval });
    }
    void decide(const std::string& id, std::uint64_t, const wuwe::agent::host::approval_view&,
        bool allow, run_callback callback) override {
      callback({ .run_id = id, .status = allow ? "completed" : "failed" });
    }
    void poll(const std::string&, std::uint64_t, run_callback callback) override {
      callback({ .status = "unexpected poll" });
    }
    void cancel(const std::string&, std::uint64_t, run_callback callback) override {
      callback({ .status = "cancelled" });
    }
  };
  ui.setWorkspaceFactory([](const QString&, workspace_catalog) { return std::make_shared<review_backend>(); });
  ui.invalidateServices();
  check(!ui.createSession().isEmpty(), "Cannot create keyboard approval fixture");
  auto card = window->findChild<QQuickItem*>("toolReview");
  auto text = window->findChild<QQuickItem*>("toolReviewText");
  auto approve = window->findChild<QQuickItem*>("approveTool");
  auto deny = window->findChild<QQuickItem*>("denyTool");
  check(card && text && approve && deny && deny->property("keyHint") == "Esc" &&
      !approve->property("keyHint").toString().isEmpty(), "Missing keyboard approval controls");
  auto request = [&](const QString& prompt) {
    ui.setDraftPrompt(prompt);
    ui.submit();
    until([&] { return card->isVisible(); }, "Approval prompt not shown");
  };
  auto key = [&](int code, Qt::KeyboardModifiers mods = Qt::NoModifier, bool repeat = false) {
    QKeyEvent press(QEvent::KeyPress, code, mods, {}, repeat);
    QCoreApplication::sendEvent(window, &press);
    QKeyEvent release(QEvent::KeyRelease, code, mods, {}, repeat);
    QCoreApplication::sendEvent(window, &release);
  };
  window->requestActivate();
  request("approve");
  until([&] {
    for (auto* button : {approve, deny}) {
      auto* labels = button->property("contentItem").value<QQuickItem*>();
      if (!labels || labels->implicitWidth() <= 0 || labels->width() < labels->implicitWidth()) return false;
    }
    return true;
  }, "Shortcut hints overflow the approval buttons");
  window->contentItem()->forceActiveFocus();
  key(Qt::Key_Return, Qt::ControlModifier);
  key(Qt::Key_Escape);
  check(card->isVisible() && deny->isVisible(), "Shortcut escaped the approval card");
  approve->forceActiveFocus(Qt::TabFocusReason);
  check(approve->hasActiveFocus(), "Cannot focus approval button");
  key(Qt::Key_Return);
  key(Qt::Key_Enter, Qt::KeypadModifier);
  key(Qt::Key_Return, Qt::ControlModifier | Qt::ShiftModifier);
  key(Qt::Key_Return, Qt::ControlModifier, true);
  key(Qt::Key_Escape, Qt::NoModifier, true);
  check(card->isVisible(), "Unexpected key or auto-repeat decided the request");
  key(Qt::Key_Return, Qt::ControlModifier);
  until([&] { return !ui.running(); }, "Ctrl+Enter did not approve");
  check(ui.status() == "completed", "Ctrl+Enter denied the request");
  request("deny");
  text->forceActiveFocus();
  key(Qt::Key_Escape);
  until([&] { return !ui.running(); }, "Esc did not deny");
  check(ui.status() == "failed", "Esc approved the request");
  request("resume");
  check(ui.approved() && !deny->isVisible(), "Approved run still offers denial");
  card->forceActiveFocus(Qt::TabFocusReason);
  key(Qt::Key_Escape);
  check(ui.approved() && card->isVisible(), "Esc changed an existing approval");
  key(Qt::Key_Enter, Qt::ControlModifier | Qt::KeypadModifier);
  until([&] { return !ui.running(); }, "Keypad shortcut did not resume");
  check(ui.status() == "completed", "Resume did not complete");
}

int main(int argc, char** argv) {
  QGuiApplication app(argc, argv);
  try {
    QTemporaryDir temp;
    check(temp.isValid(), "Missing temporary directory");
    // Explicit opt-in only. Normal CTest never uses the operator's provider.
    if (argc == 2 && QByteArray(argv[1]) == "--live") {
      auto host = desktop_backend(temp.path());
      auto sessions = std::make_shared<session_manager>(
        std::make_shared<file_session_store>(temp.path() + "/sessions"));
      controller ui(host, sessions);
      for (const auto& prompt : { "Reply only with the word ORCHID. Do not use tools.",
             "Repeat the word from your previous answer in uppercase. Do not use tools." }) {
        ui.setDraftPrompt(prompt);
        ui.submit();
        QElapsedTimer timer;
        timer.start();
        while (ui.running() && timer.elapsed() < 90000) {
          QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
          QThread::msleep(5);
        }
        check(ui.status() == "completed", "Live provider did not complete");
        const auto message = ui.messages().last().toMap();
        check(message["role"] == "assistant" && message["content"].toString().contains("ORCHID"),
          "Live context check failed");
        std::cout << "Live turn verified: ORCHID\n";
      }
      return 0;
    }
    if (argc == 3 && QByteArray(argv[1]) == "--interrupt") {
      const auto root = QString::fromLocal8Bit(argv[2]);
      auto sessions =
        std::make_shared<session_manager>(std::make_shared<file_session_store>(root + "/sessions"));
      controller child(desktop_backend(root), sessions);
      child.setDraftPrompt("first");
      child.submit();
      until([&] { return !child.approvalText().isEmpty(); }, "Child did not suspend");
      check(child.createSession().isEmpty(), "Switched while suspended");
      std::_Exit(0); // No destructors: verify recovery from the committed state alone.
    }
    endpoint server;
    qputenv("WUWE_RUNTIME_PROVIDER", "Ollama");
    qputenv("WUWE_RUNTIME_MODEL", "runtime-test");
    qputenv("WUWE_RUNTIME_BASE_URL", "http://127.0.0.1:" + QByteArray::number(server.serverPort()));
    qputenv("NO_PROXY", "127.0.0.1");
    const auto directory = temp.path() + "/sessions";
    const auto open = [&] {
      return std::make_unique<controller>(desktop_backend(temp.path()),
        std::make_shared<session_manager>(std::make_shared<file_session_store>(directory)));
    };
    QProcess child;
    child.setProcessChannelMode(QProcess::ForwardedChannels);
    child.start(app.applicationFilePath(), { "--interrupt", temp.path() });
    until([&] { return child.state() == QProcess::NotRunning; }, "Child failed to exit");
    check(child.exitStatus() == QProcess::NormalExit && child.exitCode() == 0, "Child failed");
    qputenv("WUWE_RUNTIME_MODEL", "different-model");
    auto ui = open();
    check(!ui->canSubmit() && !ui->running(), "Mismatched configuration lost pending run");
    ui.reset();
    qputenv("WUWE_RUNTIME_MODEL", "runtime-test");
    ui = open();
    until([&] { return !ui->approvalText().isEmpty(); }, "Restart lost approval");
    check(ui->approvalText().contains("local_time"), "Missing local_time approval");
    check(server.requests.size() == 1 && server.requests[0].at("stream") == true,
      "Default streaming missing");
    const auto& catalog = server.requests[0].at("tools");
    for (const auto* name : {"utc_time", "local_time", "sha256_text", "ask_user_question",
                             "request_confirmation", "request_feedback", "update_plan"})
      check(std::count_if(catalog.begin(), catalog.end(), [name](const auto& item) {
        return item.at("function").at("name") == name;
      }) == 1, "Missing or duplicate default tool");
    check(ui->createSession().isEmpty(), "Switched while suspended");
    QFile session(directory + "/" + ui->activeSessionId() + ".json");
    check(session.open(QIODevice::ReadOnly) && !session.readAll().contains("continuation"),
      "Unsafe session data");
    session.close();
    MarkdownRenderer markdown;
    const auto blocks = markdown.renderBlocks(
      "## Title\n\n```python\nx = 1  # keep comment\n```\n\n| A | B |\n| --- | --- |\n| one | two |", true);
    check(blocks.size() == 3 && blocks[0].toMap()["type"] == "html" &&
            blocks[1].toMap()["type"] == "code" &&
            blocks[1].toMap()["code"] == "x = 1  # keep comment" && blocks[2].toMap()["type"] == "table",
      "Missing structured Markdown blocks");
    const auto paragraph = markdown.renderBlocks("Normal **bold** and `code` ~~removed~~ www.example.org", true)
      .first().toMap()["html"].toString();
    check(paragraph.contains("font-size: 13px") && paragraph.contains("<code>code</code>") &&
      paragraph.contains("<del>removed</del>") && paragraph.contains("href=\"http://www.example.org\""),
      "Missing cmark-gfm styling, strikethrough or autolink");
    const auto tasks = markdown.renderBlocks("- [x] done\n- [ ] pending", false).first().toMap()["html"].toString();
    check(tasks.contains(QChar(0x2611)) && tasks.contains(QChar(0x2610)), "Task state lost in Qt rich text");
    const auto images = markdown.renderBlocks(
      "![a](file:///test.png) ![b](https://example.invalid/test.png) <img src='test.png'> "
      "[![nested](https://example.invalid/nested.png)](https://example.org) `x < y`", false);
    const auto safeHtml = images.first().toMap()["html"].toString();
    check(!safeHtml.contains("<img", Qt::CaseInsensitive) && safeHtml.count("[image]") == 3 &&
      !safeHtml.contains("test.png") && safeHtml.contains("<code>x &lt; y</code>"),
      "Markdown exposed an image resource or lost escaped code");
    ui->setImageDirectory(temp.filePath("images"));
    ImageAttachments attachments(*ui);
    skill_manager skills(temp.path());
    ui->setSkills(&skills);
    WindowChrome chrome;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("windowChrome", &chrome);
    engine.rootContext()->setContextProperty("desktopSkills", &skills);
    engine.rootContext()->setContextProperty("imageAttachments", &attachments);
    engine.rootContext()->setContextProperty("markdownRenderer", &markdown);
    engine.rootContext()->setContextProperty("desktopLayoutUrl", QUrl::fromLocalFile(temp.filePath("desktop.ini")));
    engine.rootContext()->setContextProperty("runtime", ui.get());
    engine.rootContext()->setContextProperty("extensionPanels", QVariantList{});
    engine.load(QUrl::fromLocalFile(QString::fromLocal8Bit(argv[1])));
    check(!engine.rootObjects().isEmpty(), "QML failed to load");
    auto click = [&](const char* name) {
      auto button = engine.rootObjects().first()->findChild<QObject*>(name);
      check(button && button->property("visible").toBool() &&
              QMetaObject::invokeMethod(button, "clicked"),
        "Approval button not usable");
    };
    auto list = engine.rootObjects().first()->findChild<QObject*>("agentChatList");
    check(list && !ui->editUserMessage(0, "blocked"), "Allowed editing during approval");
    click("approveTool");
    until(
      [&] { return ui->messages().last().toMap()["content"] == "part"; }, "No incremental output");
    check(ui->running() && server.requests.at(1).at("messages").back().at("role") == "tool",
      "Missing tool result");
    server.stream->write(
      "{\"message\":{\"role\":\"assistant\",\"content\":\"ial\"},\"done\":true}\n");
    server.stream->disconnectFromHost();
    until([&] { return !ui->running(); }, "No final answer");
    check(ui->messages().size() == 4 && ui->messages().last().toMap()["content"] == "partial",
      "Duplicate or missing transcript");
    auto root = engine.rootObjects().first();
    const auto usage = ui->contextUsage();
    const auto round = usage["last"].toMap();
    check(round["results"].toInt() > 0 && round["tools"].toInt() > 0 &&
      usage["history"].toInt() > 0 && !usage["compactable"].toBool(), "Missing tool round or wrong history projection");
    click("contextIndicator");
    auto popup = root->findChild<QObject*>("contextPopup");
    until([&] { return popup && popup->property("visible").toBool() && popup->property("height").toInt() > 240; },
      "Context popup is missing or clipped");
    click("contextLastRequest");
    check(popup->property("previous").toBool() && popup->property("used").toInt() == round["input"].toInt(),
      "Last request did not show the actual round breakdown");
    click("contextSettings");
    check(popup->property("editing").toBool(), "Context settings unavailable");
    auto* capacity = root->findChild<QQuickItem*>("contextWindow");
    auto* policy = root->findChild<QQuickItem*>("contextPolicy");
    check(capacity && policy && capacity->setProperty("text", "64000") && policy->setProperty("currentIndex", 1),
      "Cannot edit context policy");
    click("saveContextSettings");
    check(ui->contextUsage()["window"].toInt() == 64000 && ui->contextUsage()["threshold"].toInt() == -1 &&
      ui->contextUsage()["windowSource"] == "manual", "Context policy was not applied");
    click("contextSettings");
    click("restoreAutoWindow");
    check(capacity->property("text").toString().isEmpty() && policy->setProperty("currentIndex", 0), "Cannot reset model window");
    click("saveContextSettings");
    check(ui->contextUsage()["windowSource"] == "reference" && ui->contextUsage()["threshold"].toInt() == 0 &&
      QMetaObject::invokeMethod(popup, "close"), "Automatic window was not restored");
    auto composer = root->findChild<QQuickItem*>("agentComposer");
    check(composer && !composer->findChild<QObject*>("manageSkills") &&
      list->metaObject()->indexOfSignal("saveSkill(int)") < 0, "Skill actions leaked into chat");
    auto preferences = root->findChild<QQuickWindow*>("preferencesDialog");
    auto navigation = root->findChild<QQuickItem*>("settingsNavigation");
    check(preferences && navigation && QMetaObject::invokeMethod(preferences, "open") &&
      navigation->setProperty("currentIndex", 3), "Cannot open skill settings");
    QCoreApplication::processEvents();
    check(!preferences->findChild<QObject*>("reviewSkillConversation"), "Chat extraction action still present");
    click("openSkillLibrary");
    auto skillWindow = root->findChild<QQuickWindow*>("skillsWindow");
    check(skillWindow && skillWindow->isVisible() && skillWindow->transientParent() == preferences,
      "Missing skill center");
    auto modelChoice = skillWindow->findChild<QQuickItem*>("allowModelSkill");
    check(modelChoice && modelChoice->isVisible() && modelChoice->isEnabled() &&
      !modelChoice->property("checked").toBool(), "Missing opt-in for built-in Skill");
    click("allowModelSkill");
    check(modelChoice->property("checked").toBool() && skills.select("hello").catalog.size() == 1, "Opt-in failed");
    click("allowModelSkill");
    check(!modelChoice->property("checked").toBool() && skills.select("hello").catalog.empty(), "Opt-out failed");
    auto category = skillWindow->findChild<QObject*>("skillCategory");
    auto bulk = skillWindow->findChild<QObject*>("bulkSkillDialog");
    check(category && bulk && category->setProperty("currentIndex", 1), "Missing domain filter");
    click("allowFilteredSkills");
    check(skills.select("test").catalog.empty() && QMetaObject::invokeMethod(bulk, "accept") &&
      skills.select("test").catalog.size() == 11, "Filtered grants not confirmed or wrong scope");
    click("revokeFilteredSkills");
    check(QMetaObject::invokeMethod(bulk, "accept") && skills.select("test").catalog.empty(), "Filtered revoke");
    category->setProperty("currentIndex", category->property("count").toInt() - 1);
    click("allowFilteredSkills");
    check(QMetaObject::invokeMethod(bulk, "accept"), "Confirm engineering Skills");
    const auto engineering = skills.select("test").catalog;
    check(engineering.size() == 27 && engineering.contains("cpp-review") && !engineering.contains("review"),
      "Engineering filter included general commands or missed a workflow");
    click("revokeFilteredSkills");
    check(QMetaObject::invokeMethod(bulk, "accept") && skills.select("test").catalog.empty(), "Engineering revoke");
    category->setProperty("currentIndex", 0);
    const auto originalSkill = skillWindow->property("current").toMap();
    click("customizeSkill");
    auto files = skillWindow->findChild<QObject*>("skillFiles");
    auto skillEditor = skillWindow->findChild<QObject*>("skillBody");
    check(files && files->property("count").toInt() > 1 && skillEditor && !skillEditor->property("readOnly").toBool(), "Missing file editor");
    click("addSkillFile");
    auto filename = skillWindow->findChild<QObject*>("skillFileName");
    check(filename && filename->setProperty("text", "extra.md"), "File name input");
    click("confirmSkillFile");
    check(skillWindow->property("activeFile") == "references/extra.md" && skillEditor->setProperty("text", "Extra advice"), "Add reference");
    check(QMetaObject::invokeMethod(files, "activated", Q_ARG(int, 0)) &&
      skillEditor->property("text").toString().contains("references/extra.md"), "Switch document and link");
    click("publishSkill");
    const auto customized = skillWindow->property("current").toMap();
    check(customized["customized"].toBool() && customized["files"].toMap()["references/extra.md"] == "Extra advice",
      "Save local files");
    click("resetSkill");
    auto reset = skillWindow->findChild<QObject*>("resetSkillDialog");
    check(reset && QMetaObject::invokeMethod(reset, "accept") &&
      skillWindow->property("current").toMap()["revision"] == originalSkill["revision"], "Restore built-in");
    click("describeSkill");
    auto idea = skillWindow->findChild<QQuickItem*>("skillIdea");
    check(idea && idea->isVisible() && idea->property("text").toString().isEmpty() &&
      !skills.busy() && server.requests.size() == 2, "Skill creation should start with a blank description");
    click("newSkill");
    for (const auto field : {"skillName", "skillCommand", "skillDescription", "skillBody"})
      check(skillWindow->findChild<QObject*>(field)->setProperty("text", "weekly"), "Skill editor field");
    click("publishSkill");
    check(skills.select("/weekly input").snapshots.size() == 1, "Skill editor did not publish");
    click("useSkillInChat");
    check(!preferences->isVisible() && !skillWindow->isVisible() && ui->draftPrompt() == "/weekly ",
      "Using a skill did not return to chat");
    auto prompt = engine.rootObjects().first()->findChild<QQuickItem*>("agentPrompt");
    prompt->forceActiveFocus();
    auto slashMenu = root->findChild<QQuickItem*>("skillSuggestions");
    auto slashList = root->findChild<QQuickItem*>("slashOptions");
    auto description = root->findChild<QQuickItem*>("slashDescription");
    auto slashKey = [&](int code) {
      QKeyEvent event(QEvent::KeyPress, code, Qt::NoModifier);
      QCoreApplication::sendEvent(prompt, &event);
      QCoreApplication::processEvents();
    };
    ui->setDraftPrompt("/");
    until([&] { return slashMenu && slashMenu->isVisible() && slashList && slashList->property("count").toInt() > 4; },
      "Slash menu missing");
    auto* sendButton = root->findChild<QQuickItem*>("sendMessage");
    check(slashMenu->width() <= 280 && slashMenu->height() < composer->y() && description &&
      !description->isVisible() && sendButton && !sendButton->isEnabled(),
      "Slash menu clipped, showed unsolicited help or allowed sending a bare slash");
    auto* chatWindow = composer->window();
    chatWindow->requestActivate();
    QCoreApplication::processEvents();
    auto* row = slashList->property("currentItem").value<QQuickItem*>();
    check(row && row->height() > 0, "Missing slash menu delegate");
    const auto pos = slashList->mapToScene(QPointF(slashList->width() / 2, row->height() * 2.5));
    QMouseEvent move(QEvent::MouseMove, pos, pos, chatWindow->mapToGlobal(pos.toPoint()),
      Qt::NoButton, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(chatWindow, &move);
    QCoreApplication::processEvents();
    check(description->isVisible() && slashList->property("currentIndex").toInt() == 2,
      "Hover did not preview the Skill");
    slashKey(Qt::Key_Up);
    check(description->isVisible() && slashList->property("currentIndex").toInt() == 1,
      "Keyboard navigation did not preview the Skill");
    slashKey(Qt::Key_Down);
    slashKey(Qt::Key_Down);
    slashKey(Qt::Key_Right);
    check(slashMenu->property("page") == "skills" && slashList->property("count").toInt() == skills.items().size(),
      "All Skills is incomplete");
    slashKey(Qt::Key_Left);
    check(slashMenu->property("page").toString().isEmpty(), "Cannot return from All Skills");
    slashKey(Qt::Key_Escape);
    check(!slashMenu->isVisible() && ui->draftPrompt() == "/", "Escape changed the draft");
    ui->setDraftPrompt("/cpp-conc");
    until([&] { return slashMenu->isVisible() && slashList->property("count").toInt() == 1; }, "Missing bundled C++ Skill");
    slashKey(Qt::Key_Return);
    check(ui->draftPrompt() == "/cpp-concurrency " && !ui->running(), "Engineering command not available in plain chat");
    ui->setDraftPrompt("/WEE");
    until([&] { return slashMenu->isVisible() && slashList->property("count").toInt() == 1; }, "Skill filter failed");
    slashKey(Qt::Key_Return);
    check(ui->draftPrompt() == "/weekly " && !ui->running(), "Slash completion submitted too early");
    ui->setDraftPrompt("next");
    ui->submit();
    until([&] { return !ui->running(); }, "Second turn incomplete");
    const auto& history = server.requests.at(2).at("messages");
    check(history.size() == 3 && history[0]["content"] == "first" &&
            history[1]["content"] == "partial" && history[2]["content"] == "next",
      "Invalid multi-turn request");
    const auto original = ui->activeSessionId();
    ui->createSession();
    ui->setDraftPrompt("other");
    ui->submit();
    until([&] { return !ui->approvalText().isEmpty(); }, "Missing second review");
    check(server.requests.at(3).at("messages").size() == 1, "Session history leaked");
    click("denyTool");
    until([&] { return !ui->running(); }, "Denial did not finish");
    check(ui->status() == "failed" && server.requests.size() == 4, "Denied call resumed");
    check(ui->selectSession(original) && ui->messages().last().toMap()["content"] == "second",
      "Session switch lost answer");
    check(list->property("count").toInt() == 4 && !ui->editUserMessage(1, "tool") &&
            !ui->editUserMessage(3, "answer") && !ui->editUserMessage(0, " "),
      "Invalid grouped transcript or message editing guards");
    ui->setDraftPrompt("unsent");
    check(QMetaObject::invokeMethod(list, "beginEditMessage", Q_ARG(QVariant, 2), Q_ARG(QVariant, "next")) &&
            list->setProperty("editingMessageText", "replacement") &&
            QMetaObject::invokeMethod(list, "saveEditedMessage"), "Inline edit unavailable");
    until([&] { return !ui->running(); }, "Edit did not finish");
    check(server.requests.size() == 5 && server.requests.back()["messages"].size() == 3 &&
            server.requests.back()["messages"].back()["content"] == "replacement" &&
            ui->draftPrompt() == "unsent", "Edited prompt leaked stale history or discarded draft");
    const auto restored = open()->messages();
    check(restored.size() == 6 && restored[4].toMap()["content"] == "replacement" &&
            restored[5].toMap()["timestamp"].toLongLong() > 0, "Edited turn or time lost on reopen");
    qputenv("WUWE_RUNTIME_MODEL", "another-model");
    auto other = open();
    check(other->canSubmit() && other->activeSessionId() == ui->activeSessionId(),
      "Reopened conversation locked after model change");
    auto profile = provider_settings::environment();
    profile.profileId = "saved";
    const auto workspaceFactory = [&](const QString& folder, workspace_catalog catalog) {
      return configured_backend(profile, temp.path(), folder, catalog, nullptr, nullptr);
    };
    ui->setWorkspaceFactory(workspaceFactory);
    ui->reloadModel();
    auto send = engine.rootObjects().first()->findChild<QObject*>("sendMessage");
    check(send && send->property("enabled").toBool() && ui->draftPrompt() == "unsent" &&
      ui->operationError().isEmpty(), "Model change blocked sending or lost draft");
    click("sendMessage");
    until([&] { return !ui->running(); }, "Continuation incomplete");
    check(server.requests.size() == 6 && server.requests.back()["model"] == "another-model" &&
      server.requests.back()["messages"].size() == 5, "Direct continuation lost context");
    ui->setDraftPrompt("same profile");
    profile.model = "third-model";
    ui->reloadModel();
    check(send->property("enabled").toBool(), "Switch disabled send");
    click("sendMessage");
    until([&] { return !ui->running(); }, "Switched chat did not finish");
    check(server.requests.size() == 7 && server.requests.back()["model"] == "third-model" &&
      server.requests.back()["messages"].size() == 7, "Send button did not continue on new model");
    auto legacy = std::make_shared<session_manager>(
      std::make_shared<file_session_store>(temp.filePath("legacy")));
    legacy->updateActive([](session_record& record) {
      record.messages = {{"user", "private"}, {"assistant", "answer"}};
    });
    controller legacyChat(desktop_backend(temp.path()), legacy);
    legacyChat.setDraftPrompt("follow up");
    legacyChat.submit();
    until([&] { return !legacyChat.running(); }, "Legacy chat did not finish");
    check(server.requests.size() == 8 && server.requests.back()["messages"].size() == 3 &&
      server.requests.back()["messages"][0]["content"] == "private", "Legacy conversation lost history");
    check(attachments.filters().first().contains("*.png") && attachments.filters().first().contains("*.jpg"),
      "Missing supported image filters");
    const auto imageChat = ui->createSession();
    QImage picture(120, 90, QImage::Format_RGB32);
    picture.fill(QColor("#3279c2"));
    picture.setText("Comment", "private image metadata");
    const auto path = temp.filePath("source.png");
    check(picture.save(path) && !attachments.addFile(QUrl("https://example.invalid/remote.png")).isEmpty() &&
      !attachments.addFile(QUrl::fromLocalFile(session.fileName())).isEmpty(), "Accepted invalid or remote image");
    check(attachments.addFile(QUrl::fromLocalFile(path)).isEmpty(), "Cannot attach local PNG");
    const auto removed = ui->imageUrl(ui->draftImages().first()).toLocalFile();
    ui->discardImage(0);
    check(!QFile::exists(removed) && ui->draftImages().isEmpty(), "Discarded draft image remains");
    if (QGuiApplication::platformName() == "offscreen") {
      // Only touch the isolated platform clipboard, never the user's clipboard.
      QGuiApplication::clipboard()->setImage(picture);
      auto input = engine.rootObjects().first()->findChild<QQuickItem*>("agentPrompt");
      check(input && attachments.hasClipboardImage(), "Test clipboard unavailable");
      input->forceActiveFocus();
      QKeyEvent paste(QEvent::KeyPress, Qt::Key_V, Qt::ControlModifier);
      QCoreApplication::sendEvent(input, &paste);
      check(ui->draftImages().size() == 1, "Ctrl+V did not attach clipboard image");
      ui->discardImage(0);
    }
    for (int i = 0; i < 8; ++i)
      check(attachments.addFile(QUrl::fromLocalFile(path)).isEmpty(), "Cannot stage image");
    check(!attachments.addFile(QUrl::fromLocalFile(path)).isEmpty(), "Image count limit not enforced");
    while (ui->draftImages().size() > 1) ui->discardImage(1);
    const auto staged = ui->imageUrl(ui->draftImages().first()).toLocalFile();
    ui->reloadModel();
    check(ui->draftImages().size() == 1 && send->property("enabled").toBool(), "Image-only send disabled");
    click("sendMessage");
    until([&] { return !ui->running(); }, "Image submission incomplete");
    check(ui->status() == "completed" && ui->draftImages().isEmpty() && server.requests.size() == 9,
      "Image submission failed");
    const auto& sent = server.requests.back().at("messages").back();
    const auto png = QByteArray::fromBase64(QByteArray::fromStdString(sent.at("images").at(0).get<std::string>()));
    const auto decoded = QImage::fromData(png);
    check(decoded.size() == picture.size() && decoded.pixelColor(0, 0) == picture.pixelColor(0, 0) &&
      !png.contains("private image metadata"), "Wrong image pixels or leaked metadata");
    QFile saved(directory + "/" + imageChat + ".json");
    check(saved.open(QIODevice::ReadOnly), "Image session missing");
    const auto stored = saved.readAll();
    saved.close();
    check(stored.contains("imageIds") && !stored.contains("source.png") && !stored.contains("iVBOR"), "Unsafe image history");
    auto window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    check(window && window->title() == "Wuwe Desktop", "Unexpected desktop window title");
    auto findVisible = [](auto&& self, QQuickItem* item, const QString& name) -> QQuickItem* {
      if (item->objectName() == name && item->isVisible() && item->opacity() > 0) return item;
      for (auto child : item->childItems())
        if (auto match = self(self, child, name)) return match;
      return nullptr;
    };
    auto outline = window->findChild<QQuickItem*>("agentConversationOutline");
    auto rail = window->findChild<QQuickItem*>("conversationOutlineRail");
    check(outline && rail && outline->isVisible() && rail->property("count").toInt() == 1,
      "Single image turn missing from conversation outline");
    auto sidebar = window->findChild<QQuickItem*>("chatHistoryList");
    check(sidebar, "Missing chat history");
    auto visible = [&](const QString& name) { return findVisible(findVisible, sidebar, name); };
    auto focusRow = [&](const QString& name) {
      window->requestActivate();
      QCoreApplication::processEvents();
      until([&] { return visible(name); }, "Sidebar row missing");
      auto row = visible(name);
      row->forceActiveFocus(Qt::TabFocusReason);
      check(row->hasActiveFocus(), "Sidebar keyboard focus lost");
    };
    focusRow("historyChat-" + imageChat);
    auto more = visible("chatActions");
    check(more && QMetaObject::invokeMethod(more, "clicked"), "Conversation actions missing");
    auto menu = more->findChild<QObject*>("chatActionsMenu");
    check(menu && menu->property("visible").toBool(), "Action menu did not open");
    auto rename = menu->findChild<QObject*>("renameChat");
    check(rename && QMetaObject::invokeMethod(rename, "clicked"), "Cannot trigger rename");
    until([&]{ return findVisible(findVisible, window->contentItem(), "chatTitleEditor"); }, "Rename editor did not open");
    auto editor = findVisible(findVisible, window->contentItem(), "chatTitleEditor");
    editor->setProperty("text", "Screenshot");
    QMetaObject::invokeMethod(editor, "accepted");
    check(ui->activeSessionId() == imageChat && ui->searchChats("screenshot").size() == 1 &&
      !ui->searchChats("replacement").isEmpty(), "Rename or message search failed");
    auto reopened = open();
    check(reopened->messages().first().toMap()["imageIds"].toStringList().size() == 1, "Image lost on reopen");
    click("searchChats");
    auto search = engine.rootObjects().first()->findChild<QQuickWindow*>("agentConversationSearchWindow");
    check(search && search->isVisible(), "Search window did not open");
    auto query = search->findChild<QObject*>("queryField");
    check(query && query->setProperty("text", "screenshot") && QMetaObject::invokeMethod(query, "accepted") &&
      !search->isVisible() && ui->activeSessionId() == imageChat, "Search result did not open");
    ui->setDraftPrompt("text after image");
    click("sendMessage");
    until([&] { return !ui->running(); }, "Follow-up incomplete");
    check(server.requests.size() == 10 && server.requests.back()["messages"].size() == 3 &&
      server.requests.back().dump().find("iVBOR") == std::string::npos,
      "Historical image sent again");
    check(rail->property("count").toInt() == 2, "Short conversation outline missing turns");
    const auto jump = [&](int index) {
      auto tick = findVisible(findVisible, rail, "conversationOutlineTurn" + QString::number(index));
      check(tick && QMetaObject::invokeMethod(tick, "clicked"), "Cannot click outline turn");
      check(outline->property("activeIndex").toInt() == index, "Outline selection not updated");
    };
    jump(1);
    for (int i = 0; i < 4; ++i) {
      ui->setDraftPrompt(QStringLiteral("Turn %1").arg(i));
      ui->submit();
      until([&] { return !ui->running(); }, "Long conversation did not finish");
    }
    until([&] { return rail->property("count").toInt() == 6 && !list->property("layoutPending").toBool() &&
      list->property("contentY").toReal() > 0; }, "Long conversation missing navigation marks");
    jump(0);
    check(list->property("contentY").toReal() <= 11 && !list->property("followingTail").toBool(),
      "Jump to first turn did not stop tail tracking");
    jump(3);
    check(list->property("navigationRow").toInt() == 6 && list->property("contentY").toReal() > 100,
      "Jump to a middle turn did not scroll");
    check(QMetaObject::invokeMethod(list, "cancelJump") && list->property("navigationRow").toInt() == -1,
      "Manual scrolling did not release navigation");
    check(ui->removeSession(imageChat) && !QFile::exists(staged), "Image not removed with chat");
    check(!ui->createSession().isEmpty() && !outline->isVisible(), "Empty chat retained an old outline");

    // ReArk's composer contract: ghost text is separate from the draft and never submits.
    ui->setPromptSuggestionsEnabled(true);
    auto input = window->findChild<QQuickItem*>("agentPrompt");
    auto hint = window->findChild<QQuickItem*>("agentPromptHint");
    check(input && hint, "Suggestion controls missing");
    const auto askForHint = [&] {
      const auto previous = server.requests.size();
      ui->setDraftPrompt("Inspect this");
      ui->submit();
      until([&] { return !ui->running(); }, "Suggestion turn stalled");
      check(server.requests.size() == previous + 1 && hint->isVisible() &&
        hint->property("text") == "Check the trace" && !send->property("enabled").toBool() &&
        ui->draftPrompt().isEmpty() && ui->messages().last().toMap()["content"] == "Done",
        "Suggestion caused another call, became a draft, or leaked into the transcript");
      for (const auto& message : server.requests.back()["messages"])
        if (message["role"] == "assistant") check(message["content"] == "Done", "Hint entered history");
    };
    auto press = [&](int key, Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
      QKeyEvent event(QEvent::KeyPress, key, modifiers);
      QCoreApplication::sendEvent(input, &event);
      QCoreApplication::processEvents();
    };
    askForHint();
    input->forceActiveFocus();
    press(Qt::Key_Right, Qt::ShiftModifier);
    check(ui->draftPrompt().isEmpty(), "Modified arrow accepted hint");
    QInputMethodEvent composition(QStringLiteral("ni"), {});
    QCoreApplication::sendEvent(input, &composition);
    press(Qt::Key_Right);
    check(!hint->isVisible() && ui->draftPrompt().isEmpty(), "IME arrow accepted hint");
    QInputMethodEvent clearComposition;
    QCoreApplication::sendEvent(input, &clearComposition);
    press(Qt::Key_Right);
    check(ui->draftPrompt() == "Check the trace" && !ui->running() && !hint->isVisible() &&
      input->property("cursorPosition").toInt() == ui->draftPrompt().size(), "Right did not just insert");
    check(QMetaObject::invokeMethod(input, "undo") && ui->draftPrompt().isEmpty() && !hint->isVisible(),
      "Suggestion acceptance was not undoable");
    askForHint();
    press(Qt::Key_Escape);
    check(ui->promptSuggestion().isEmpty() && ui->draftPrompt().isEmpty(), "Escape did not dismiss");
    askForHint();
    check(attachments.addFile(QUrl::fromLocalFile(path)).isEmpty() && ui->promptSuggestion().isEmpty(),
      "Attachment did not dismiss suggestion");
    ui->discardImage(0);
    askForHint();
    check(!ui->createSession().isEmpty() && ui->promptSuggestion().isEmpty(), "Hint crossed chats");
    ui->setPromptSuggestionsEnabled(false);

    QTemporaryDir projects;
    const auto folder = projects.filePath("first/demo #1");
    const auto otherFolder = projects.filePath("second/demo #1");
    check(QDir().mkpath(folder) && QDir().mkpath(otherFolder), "Cannot create project fixtures");
    const auto projectUrl = QUrl::fromLocalFile(QFileInfo(folder).canonicalFilePath());
    check(visible("openProject"), "Project picker missing");
    const auto regularRows = sidebar->property("count").toInt() - 1; // Exclude the empty-state shortcut.
    auto projectButton = window->findChild<QQuickItem*>("composerProject");
    auto branchLabel = window->findChild<QQuickItem*>("composerGitBranch");
    auto connection = window->findChild<QQuickItem*>("composerConnection");
    check(projectButton && projectButton->isVisible() && connection && !connection->isVisible() &&
      branchLabel && !branchLabel->isVisible(), "Ordinary chat shows a stale workspace");
    const auto emptyId = ui->activeSessionId();
    ui->setDraftPrompt("unfinished draft");
    check(attachments.addFile(QUrl::fromLocalFile(path)).isEmpty(), "Cannot stage a project attachment");
    const auto draft = ui->draftImages();
    check(!ui->openWorkspace(QUrl::fromLocalFile(projects.filePath("missing")), true) &&
      ui->activeSessionId() == emptyId && ui->workspace().isEmpty() && ui->draftImages() == draft,
      "Failed project selection changed the draft");
    check(ui->openWorkspace(projectUrl, true) && ui->activeSessionId() == emptyId &&
      ui->draftPrompt() == "unfinished draft" && ui->draftImages() == draft && connection->isVisible() &&
      projectButton->property("text") == "demo #1", "Composer project selection lost the empty chat or draft");
    ui->discardImage(0);
    const auto firstChat = ui->activeSessionId();
    check(ui->renameSession(firstChat, "First project chat"), "Cannot name project chat");
    focusRow("projectRow");
    check(visible("newProjectChat") && visible("projectActions"), "Keyboard focus did not reveal project actions");
    auto permission = window->findChild<QObject*>("workspacePermission");
    const auto otherUrl = QUrl::fromLocalFile(QFileInfo(otherFolder).canonicalFilePath());
    check(permission && !ui->createProjectChat(otherUrl) && ui->activeSessionId() == firstChat,
      "A same-name folder not in the sidebar opened without confirmation");
    check(QMetaObject::invokeMethod(window, "confirmProject", Q_ARG(QVariant, QVariant(otherUrl)),
      Q_ARG(QVariant, QVariant(false))) && permission->property("visible").toBool() &&
      permission->property("folder").toUrl() == otherUrl && ui->activeSessionId() == firstChat,
      "Opening an unregistered folder bypassed confirmation");
    auto warning = permission->findChild<QQuickItem*>("workspaceCommandWarning");
    auto trustNotice = permission->findChild<QQuickItem*>("workspaceTrustNotice");
    check(trustNotice && trustNotice->isVisible() && trustNotice->property("text").toString().contains("reconnect"),
      "Folder trust prompt did not disclose automatic reconnection");
    check(!permission->findChild<QObject*>("workspaceExecution") && warning && warning->isVisible() &&
      permission->property("folderName") == "demo #1" &&
      permission->property("displayPath").toString() == QDir::toNativeSeparators(otherUrl.toLocalFile()),
      "Project consent missing warning or showing a second command switch");
    check(QMetaObject::invokeMethod(permission->findChild<QObject*>("cancelWorkspace"), "clicked") &&
      ui->activeSessionId() == firstChat && ui->permissionMode() == "manual" && ui->workspaceConnected(),
      "Cancel changed permissions or chat");
    prompt->forceActiveFocus();
    ui->setDraftPrompt("/permissions");
    until([&] { return slashMenu->isVisible(); }, "Permission shortcut missing");
    slashKey(Qt::Key_Return);
    auto permissionPopup = window->findChild<QObject*>("permissionMenu");
    check(permissionPopup && permissionPopup->property("visible").toBool() && ui->draftPrompt().isEmpty() &&
      ui->permissionMode() == "manual" && QMetaObject::invokeMethod(permissionPopup, "close"),
      "Slash shortcut changed the mode instead of opening the existing picker");
    ui->setDraftPrompt("unfinished draft");
    click("composerPermissions");
    auto manual = window->findChild<QQuickItem*>("manualPermission");
    auto automatic = window->findChild<QQuickItem*>("autoPermission");
    check(manual && manual->isVisible() && manual->property("chosen").toBool() && automatic &&
      automatic->isEnabled() && !automatic->property("chosen").toBool(), "Incorrect permission menu state");
    click("autoPermission");
    check(!permission->property("visible").toBool() && !automatic->isVisible() &&
      ui->permissionMode() == "auto" && ui->activeSessionId() == firstChat &&
      ui->draftPrompt() == "unfinished draft", "Auto prompted, kept its menu open or lost the chat draft");
    click("composerConnection");
    click("disconnectProject");
    check(!ui->reconnectWorkspace() && !ui->workspaceConnected(), "Saved Auto silently enabled commands");
    click("composerConnection");
    check(permission->property("mode") == "auto" && warning->isVisible() &&
      trustNotice->property("text").toString().contains("reconnects in Auto") &&
      QMetaObject::invokeMethod(permission, "reject") && !ui->workspaceConnected(), "Cancel reconnected Auto");
    click("composerConnection");
    check(permission->property("mode") == "auto" && warning->isVisible() &&
      QMetaObject::invokeMethod(permission, "accept") && ui->permissionMode() == "auto" &&
      ui->workspaceConnected(), "Reconnect did not disclose or restore Auto");
    click("composerPermissions");
    check(automatic->property("chosen").toBool() && !manual->property("chosen").toBool(), "Auto selection stale");
    click("manualPermission");
    check(!permission->property("visible").toBool() && ui->permissionMode() == "manual" &&
      ui->activeSessionId() == firstChat && ui->draftPrompt() == "unfinished draft", "Manual prompted or lost draft");
    click("composerPermissions");
    click("autoPermission");
    check(ui->permissionMode() == "auto" && !permission->property("visible").toBool(), "Auto prompted on repeat selection");
    focusRow("projectRow");
    check(QMetaObject::invokeMethod(visible("newProjectChat"), "clicked") && !permission->property("visible").toBool() &&
      ui->workspace() == projectUrl.toLocalFile() && ui->workspaceConnected() && ui->permissionMode() == "manual" &&
      ui->activeSessionId() != firstChat && ui->messages().isEmpty() && ui->draftPrompt().isEmpty(),
      "Connected project prompted again or inherited the Auto chat's state");
    const auto secondChat = ui->activeSessionId();
    check(ui->selectSession(firstChat) && ui->permissionMode() == "auto", "New chat changed the previous chat's permissions");
    ui->disconnectWorkspace();
    check(ui->selectSession(secondChat) && ui->permissionMode() == "manual", "New chat inherited Auto");
    check(sidebar->property("count").toInt() == regularRows + 3, "Two chats should share one project row");
    ui->disconnectWorkspace();
    focusRow("projectRow");
    check(QMetaObject::invokeMethod(visible("newProjectChat"), "clicked") && !permission->property("visible").toBool() &&
      ui->workspaceConnected() && ui->permissionMode() == "manual" && ui->activeSessionId() != secondChat &&
      ui->workspace() == projectUrl.toLocalFile() && ui->canSubmit(),
      "Project plus prompted or failed after all chats disconnected");
    for (int i = 0; i < 3; ++i) check(ui->openWorkspace(projectUrl), "Cannot add chat to project");
    until([&] { return visible("projectShowMore"); }, "Long project was not shortened");
    check(!visible("historyChat-" + firstChat) && QMetaObject::invokeMethod(visible("projectShowMore"), "clicked"),
      "Cannot expand long project");
    until([&] { return visible("historyChat-" + firstChat); }, "Show more lost older chat");
    check(visible("historyChat-" + firstChat)->property("leftPadding").toInt() == 11 &&
      visible("projectShowMore") && visible("projectShowMore")->property("leftPadding").toInt() == 11,
      "Project chats or their action row reserve unused icon space");
    check(QMetaObject::invokeMethod(visible("projectRow"), "clicked") &&
      sidebar->property("count").toInt() == regularRows + 1, "Project collapse hid ordinary chats or left children");
    click("searchChats");
    check(query->setProperty("text", "First project chat") && QMetaObject::invokeMethod(query, "accepted") &&
      ui->activeSessionId() == firstChat, "Search cannot open collapsed project chat");
    until([&] { return visible("historyChat-" + firstChat); }, "Search did not reveal the project chat");
    auto menuAction = [&](const QString& rowName, bool project, const QString& action) {
      focusRow(rowName);
      auto trigger = visible(project ? "projectActions" : "chatActions");
      check(trigger && QMetaObject::invokeMethod(trigger, "clicked"), "Cannot open history menu");
      auto item = trigger->findChild<QObject*>(action);
      check(item && item->property("visible").toBool() && QMetaObject::invokeMethod(item, "clicked"),
        "Missing history action");
      QCoreApplication::processEvents();
    };
    const auto chatRow = "historyChat-" + firstChat;
    menuAction("projectRow", true, "renameProject");
    until([&] { return visible("projectTitleEditor"); }, "Project rename editor missing");
    auto name = visible("projectTitleEditor");
    check(name->setProperty("text", "Sample project") && QMetaObject::invokeMethod(name, "accepted"), "Cannot rename project");
    until([&] { return visible("projectRow") && visible("projectRow")->property("text") == "Sample project"; },
      "Project alias missing");
    check(ui->workspace() == projectUrl.toLocalFile() && QDir(folder).exists() &&
      projectButton->property("text") == "Sample project", "Project alias and composer diverged");
    menuAction(chatRow, false, "pinChat");
    until([&] { return visible(chatRow) && visible(chatRow)->property("pinned").toBool(); }, "Pinned chat missing");
    check(sidebar->property("count").toInt() == regularRows + 8, "Pinned chat duplicated in project");
    menuAction(chatRow, false, "pinChat");
    menuAction("projectRow", true, "hideProject");
    check(!visible("projectRow") && visible("showHiddenProjects") && ui->searchChats("First project chat").size() == 1,
      "Hiding a project lost history or left the row visible");
    check(QMetaObject::invokeMethod(visible("showHiddenProjects"), "clicked"), "Cannot show hidden projects");
    menuAction("projectRow", true, "hideProject");
    check(ui->openWorkspace(QUrl::fromLocalFile(otherFolder)) &&
      sidebar->property("count").toInt() == regularRows + 10, "Same-name folders merged");
    const auto lastChat = ui->activeSessionId();
    menuAction(chatRow, false, "toggleUnread");
    check(visible(chatRow) && visible(chatRow)->property("unread").toBool(), "Unread marker missing");
    check(QMetaObject::invokeMethod(visible(chatRow), "clicked") && ui->activeSessionId() == firstChat,
      "Cannot select unread chat");
    until([&] { return visible(chatRow) && !visible(chatRow)->property("unread").toBool(); },
      "Opening a conversation did not clear its unread mark");
    check(ui->selectSession(lastChat), "Cannot return to second project");
    menuAction("projectRow", true, "pinProject");
    until([&] { return visible("projectRow") && visible("projectRow")->property("pinned").toBool(); },
      "Cannot pin project");
    auto restarted = open();
    restarted->setWorkspaceFactory(workspaceFactory);
    check(restarted->activeSessionId() == lastChat && restarted->workspaceConnected() &&
      restarted->permissionMode() == "manual" && restarted->canSubmit() && restarted->operationError().isEmpty(),
      "Trusted project did not reconnect on restart");
    click("newChat");
    check(ui->workspace().isEmpty() && ui->removeSession(lastChat) && !ui->createProjectChat(otherUrl) &&
      sidebar->property("count").toInt() == regularRows + 8, "Removed project lingered or global chat inherited a workspace");
    menuAction("projectRow", true, "pinProject");
    menuAction(chatRow, false, "pinChat");
    menuAction(chatRow, false, "toggleUnread");
    check(visible("projectRow") && QMetaObject::invokeMethod(visible("projectRow"), "clicked"), "Cannot fold pinned project");
    delete window; // Flush QtCore.Settings to the isolated desktop.ini before recreating the UI.
    engine.load(QUrl::fromLocalFile(QString::fromLocal8Bit(argv[1])));
    check(!engine.rootObjects().isEmpty(), "Cannot reopen the desktop");
    window = qobject_cast<QQuickWindow*>(engine.rootObjects().last());
    sidebar = window->findChild<QQuickItem*>("chatHistoryList");
    until([&] { return visible("projectRow") && visible(chatRow); }, "Pinned rows not restored");
    check(visible("projectRow")->property("text") == "Sample project" &&
      visible("projectRow")->property("pinned").toBool() && !visible("projectRow")->property("open").toBool() &&
      visible(chatRow)->property("pinned").toBool() && visible(chatRow)->property("unread").toBool(),
      "Project and conversation preferences did not survive a desktop restart");
    auto searchButton = window->findChild<QQuickItem*>("searchChats");
    check(searchButton && QMetaObject::invokeMethod(searchButton, "clicked"), "Search missing after restart");
    search = window->findChild<QQuickWindow*>("agentConversationSearchWindow");
    check(search && search->isVisible(), "Search window missing after restart");
    query = search->findChild<QObject*>("queryField");
    check(query && query->setProperty("text", "sample PROJECT") && QMetaObject::invokeMethod(query, "accepted") &&
      !search->isVisible() && ui->workspace() == projectUrl.toLocalFile(), "Project alias search failed");

    // Explicit disconnect wins over saved trust and Auto permission, even after restart.
    check(ui->selectSession(firstChat), "Cannot select the saved Auto chat");
    auto fresh = open();
    fresh->setWorkspaceFactory(workspaceFactory);
    engine.rootContext()->setContextProperty("runtime", fresh.get());
    check(fresh->activeSessionId() == firstChat && fresh->permissionMode() == "auto" && !fresh->workspaceConnected(),
      "Explicitly disconnected Auto chat reconnected on restart");
    permission = window->findChild<QObject*>("workspacePermission");
    focusRow("projectRow");
    check(QMetaObject::invokeMethod(visible("newProjectChat"), "clicked") && !permission->property("visible").toBool() &&
      fresh->activeSessionId() != firstChat && fresh->workspace() == projectUrl.toLocalFile() && fresh->canSubmit() &&
      fresh->permissionMode() == "manual" && fresh->messages().isEmpty(),
      "Saved project plus after restart did not directly connect a new Manual chat");
    const auto newId = fresh->activeSessionId();
    check(fresh->selectSession(firstChat) && !fresh->workspaceConnected() && fresh->permissionMode() == "auto" &&
      fresh->removeSession(newId), "Project plus reconnected or modified the original Auto chat");
    engine.rootContext()->setContextProperty("runtime", ui.get());

    // The composer changes scope without moving history or reusing approvals.
    ui->setDraftPrompt("carry only this draft");
    click("composerProject");
    click("leaveProject");
    const auto ordinary = ui->activeSessionId();
    check(ui->workspace().isEmpty() && ui->draftPrompt() == "carry only this draft", "Leaving project lost draft");
    click("composerProject");
    auto options = window->findChild<QQuickItem*>("composerProjects");
    until([&] { return options && findVisible(findVisible, options, "composerProjectOption_0"); }, "Project menu empty");
    auto option = findVisible(findVisible, options, "composerProjectOption_0");
    check(option->property("text") == "Sample project" && QMetaObject::invokeMethod(option, "clicked"),
      "Composer failed to reuse the sidebar alias");
    permission = window->findChild<QObject*>("workspacePermission");
    check(permission->property("visible").toBool() && ui->workspace().isEmpty() &&
      QMetaObject::invokeMethod(permission, "accept") && ui->activeSessionId() == ordinary &&
      ui->workspace() == projectUrl.toLocalFile() && ui->draftPrompt() == "carry only this draft",
      "Composer did not apply selected folder with explicit confirmation");
    check(ui->selectSession(original) && !ui->messages().isEmpty(), "Previous chat missing");
    ui->setDraftPrompt("new project question");
    check(ui->openWorkspace(projectUrl, true) && ui->activeSessionId() != original && ui->messages().isEmpty() &&
      ui->draftPrompt() == "new project question", "Existing chat was silently reassigned or history leaked");

    if (!QStandardPaths::findExecutable("git").isEmpty()) {
      // Only touch the temporary fixture. Git resolves a worktree pointer from a nested folder.
      const auto gitDir = projects.filePath("metadata");
      check(QDir().mkpath(gitDir + "/objects") && QDir().mkpath(gitDir + "/refs"), "Cannot create Git fixture");
      const auto write = [](const QString& fileName, const QByteArray& contents) {
        QSaveFile file(fileName);
        check(file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size() && file.commit(),
          "Cannot update Git fixture");
      };
      check(QDir().mkpath(gitDir + "/refs/heads/feature"), "Cannot prepare local branches");
      write(gitDir + "/refs/heads/feature/runtime", "0123456789abcdef0123456789abcdef01234567\n");
      write(gitDir + "/refs/heads/main", "1123456789abcdef0123456789abcdef01234567\n");
      write(gitDir + "/HEAD", "ref: refs/heads/feature/runtime\n");
      write(projects.filePath("first/.git"), "gitdir: ../metadata\n");
      ui->refreshGitBranch();
      branchLabel = window->findChild<QQuickItem*>("composerGitBranch");
      until([&] { return branchLabel->isVisible() && branchLabel->property("text") == "feature/runtime"; },
        "Git branch missing in composer");
      const auto requestsBeforePicker = server.requests.size();
      const auto savedDraft = ui->draftPrompt();
      auto branchPopup = window->findChild<QObject*>("gitBranchMenu");
      auto picker = window->findChild<QObject*>("gitBranchPicker");
      auto branchSearch = window->findChild<QQuickItem*>("gitBranchSearch");
      auto branchList = window->findChild<QQuickItem*>("gitBranchList");
      check(branchPopup && picker && branchSearch && branchList, "Branch picker missing");
      if (QGuiApplication::platformName() == "offscreen") {
        click("composerGitBranch");
        click("copyGitBranch");
        check(QGuiApplication::clipboard()->text() == "feature/runtime" && !branchPopup->property("visible").toBool(),
          "Did not copy the full branch name");
      }
      click("composerGitBranch");
      click("switchGitBranch");
      until([&] { return branchList->property("count").toInt() == 2 && branchSearch->hasActiveFocus(); },
        "Local branch search unavailable");
      auto currentBranch = findVisible(findVisible, branchList, "gitBranchOption_0");
      check(currentBranch && currentBranch->property("chosen").toBool() && !ui->draftBranchSwitch("not-a-branch") &&
        !ui->draftBranchSwitch("feature/runtime"), "Current or unknown branch accepted");
      branchSearch->setProperty("text", "none");
      check(branchList->property("count").toInt() == 0, "Unmatched search kept results");
      branchSearch->setProperty("text", "MAI");
      until([&] { return branchList->property("count").toInt() == 1 &&
        findVisible(findVisible, branchList, "gitBranchOption_0"); }, "Case-insensitive branch search failed");
      auto target = findVisible(findVisible, branchList, "gitBranchOption_0");
      check(target->property("modelData") == "main" && QMetaObject::invokeMethod(target, "clicked") &&
        !picker->property("visible").toBool() && !branchPopup->property("visible").toBool() &&
        ui->draftPrompt().startsWith(savedDraft + "\n") && ui->draftPrompt().contains("main") &&
        !ui->running() && server.requests.size() == requestsBeforePicker && ui->gitBranch() == "feature/runtime",
        "Branch choice sent a request, lost a draft or directly changed HEAD");
      ui->setDraftPrompt(savedDraft);
      const auto originalWidth = window->width();
      window->setWidth(window->minimumWidth());
      auto modeButton = window->findChild<QQuickItem*>("composerPermissions");
      auto modelButton = window->findChild<QQuickItem*>("chatModelSelector");
      until([&] {
        return modeButton && modeButton->isVisible() && modeButton->width() >= modeButton->implicitWidth() &&
          modelButton && modelButton->x() >= modeButton->x() + modeButton->width() &&
          modelButton->x() + modelButton->width() <= modelButton->parentItem()->width() + 1;
      }, "Permission selector overlaps the model at minimum width");
      click("composerGitBranch");
      click("switchGitBranch");
      until([&] { return branchList->property("count").toInt() == 2; }, "Could not reopen branch list");
      const auto actionRow = window->findChild<QQuickItem*>("switchGitBranch");
      check(actionRow && (branchList->mapToScene({0, 0}).x() > actionRow->mapToScene({actionRow->width(), 0}).x() ||
        branchList->mapToScene({branchList->width(), 0}).x() < actionRow->mapToScene({0, 0}).x()),
        "Branch chooser overlapped the parent menu at minimum width");
      window->setWidth(originalWidth);
      write(gitDir + "/HEAD", "ref: refs/heads/feature/changed\n");
      until([&] { return ui->gitBranch() == "feature/changed"; }, "Atomic checkout did not refresh Git branch");
      check(!branchPopup->property("visible").toBool() && !picker->property("visible").toBool(),
        "Stale branch menu survived a checkout");
      write(gitDir + "/HEAD", "0123456789abcdef0123456789abcdef01234567\n");
      until([&] { return ui->gitBranch().endsWith("0123456789"); }, "Detached HEAD missing");
      click("composerConnection");
      click("disconnectProject");
      check(!ui->workspaceConnected() && !branchLabel->isVisible() && ui->gitBranch().isEmpty(),
        "Stale branch shown after disconnect");
      click("composerConnection");
      check(permission->property("visible").toBool() && permission->property("reconnecting").toBool() &&
        permission->property("displayPath").toString() == QDir::toNativeSeparators(ui->workspace()) &&
        permission->property("mode") == "manual" && !permission->findChild<QObject*>("workspaceExecution") &&
        QMetaObject::invokeMethod(permission, "accept"), "Reconnect did not preserve the saved permissions");
      check(ui->openWorkspace(QUrl::fromLocalFile(otherFolder), true), "Cannot select non-Git project");
      QThreadPool::globalInstance()->waitForDone();
      QCoreApplication::processEvents();
      check(ui->gitBranch().isEmpty() && !branchLabel->isVisible(), "Late Git response crossed projects");
    }
    // Exercise the actual reconnect popup against an old project record.
    file_session_store oldStore(directory);
    auto oldChat = oldStore.load(ui->activeSessionId());
    check(oldChat && oldChat->active_run_id.isEmpty(), "Missing project fixture");
    oldChat->permission_mode.reset();
    oldChat->execution_enabled = false;
    oldStore.save(*oldChat);
    auto migrated = open();
    migrated->setWorkspaceFactory([&](const QString& root, workspace_catalog catalog) {
      return configured_backend(profile, temp.path(), root, catalog, nullptr, nullptr);
    });
    check(migrated->legacyWorkspace() && !migrated->workspaceConnected(), "Legacy project connected silently");
    engine.rootContext()->setContextProperty("runtime", migrated.get());
    click("composerConnection");
    check(permission->property("migrating").toBool() && permission->property("mode") == "manual" &&
      QMetaObject::invokeMethod(permission, "reject") && !migrated->workspaceConnected() &&
      !oldStore.load(oldChat->id)->permission_mode, "Cancelling migration changed permissions");
    click("composerConnection");
    check(QMetaObject::invokeMethod(permission, "accept") && migrated->workspaceConnected() &&
      !migrated->legacyWorkspace() && migrated->permissionMode() == "manual" &&
      oldStore.load(oldChat->id)->permission_mode == workspace_mode::manual, "Legacy reconnect did not migrate");
    engine.rootContext()->setContextProperty("runtime", ui.get());
    check(!ui->createSession().isEmpty(), "Cannot start skill conversation");
    ui->setPromptSuggestionsEnabled(false);
    ui->setDraftPrompt("/weekly sample");
    ui->submit();
    until([&] { return !ui->running(); }, "Skill conversation did not finish");
    const auto& sentSkill = server.requests.back();
    check(sentSkill.at("messages").size() == 2 && sentSkill["messages"][0]["role"] == "user" &&
      sentSkill["messages"][0]["content"] == "weekly" && sentSkill["messages"][1]["content"] == "sample" &&
      (!sentSkill.contains("tools") || sentSkill["tools"].empty()), "Skill prompt or tool isolation failed");
    ui->setDraftPrompt("/write second");
    ui->submit();
    until([&] { return !ui->running(); }, "Built-in skill did not finish");
    const auto& builtIn = server.requests.back().at("messages");
    check(builtIn.front()["role"] == "system" && builtIn.back()["content"] == "second" && builtIn.size() == 4,
      "Built-in not projected or personal skill leaked");
    check(skills.publish({ { "command", "digest" }, { "name", "Digest" }, { "description", "Summarize" },
      { "keywords", "daily summary" }, { "autoMatch", true }, { "tools", "none" },
      { "body", "Use short bullets" } }).isEmpty(), "Cannot create automatic skill");
    ui->setDraftPrompt("daily summary please");
    ui->submit();
    until([&] { return !ui->running(); }, "Automatic skill did not finish");
    check(server.requests.back().at("messages").front().at("content") == "Use short bullets" &&
      ui->messages().at(ui->messages().size() - 2).toMap()["content"] == "daily summary please",
      "Auto-match failed or rewrote the user message");
    check(!ui->createSession().isEmpty(), "Cannot start interaction conversation");
    ui->setDraftPrompt("review the store");
    ui->submit();
    // The original window was destroyed for the restart fixture.
    composer = window->findChild<QQuickItem*>("agentComposer");
    list = window->findChild<QObject*>("agentChatList");
    check(composer && list, "Missing controls after restart");
    auto panel = window->findChild<QQuickItem*>("interactionPanel");
    until([&] { return panel && panel->isVisible() && panel->height() > 100 &&
      findVisible(findVisible, panel, "choice-0-0"); }, "Question form missing");
    auto submitAnswer = window->findChild<QQuickItem*>("sendInteraction");
    check(!composer->isVisible() && submitAnswer && !submitAnswer->isEnabled(), "Preselected a recommendation");
    auto choice = findVisible(findVisible, panel, "choice-0-0");
    auto answer = findVisible(findVisible, panel, "answer-1");
    check(choice && QMetaObject::invokeMethod(choice, "clicked") && !submitAnswer->isEnabled() && answer &&
      answer->setProperty("text", "local-index"), "Question input failed");
    until([&] { return submitAnswer->isEnabled(); }, "Complete response not enabled");
    check(ui->approvalText().isEmpty(), "Question shown as an approval");
    click("sendInteraction");
    until([&] { return !ui->running(); }, "Question never completed");
    const auto& reply = server.requests.back()["messages"].back();
    check(ui->status() == "completed", "Interaction run did not complete successfully");
    check(reply["role"] == "tool", "Provider received no tool result");
    check(reply.dump().find("local-index") != std::string::npos, "Provider lost the free text answer");
    check(reply.dump().find("SQLite") != std::string::npos, "Provider lost the selected option");
    check(composer->isVisible(), "Composer not restored after interaction");
    const auto countBeforeRating = server.requests.size();
    auto* chat = qobject_cast<QQuickItem*>(list);
    check(chat, "Missing chat list after desktop restart");
    const auto rateName = "rateAnswer" + QString::number(list->property("count").toInt() - 1);
    until([&] { return findVisible(findVisible, chat, rateName); }, "Feedback action missing");
    check(QMetaObject::invokeMethod(findVisible(findVisible, chat, rateName), "clicked"), "Cannot open rating");
    auto rating = window->findChild<QObject*>("answerFeedback");
    until([&] { return rating && rating->property("visible").toBool(); }, "Rating not visible");
    auto body = rating->property("contentItem").value<QQuickItem*>();
    auto helpful = findVisible(findVisible, body, "feedback-positive");
    check(helpful && QMetaObject::invokeMethod(helpful, "clicked"), "Rating unavailable");
    auto* ratingNote = findVisible(findVisible, body, "feedbackComment");
    check(ratingNote && ratingNote->setProperty("text", "keep this draft"), "Rating note unavailable");
    // A second Host commits while the first editor remains open.
    const auto savedChat = file_session_store(directory).load(ui->activeSessionId());
    const auto& answerRow = savedChat->messages.back();
    const auto peer = workspaceFactory({}, workspace_catalog::current);
    const auto targetRun = answerRow.run_id.toStdString();
    const auto conversation = savedChat->conversation_id.toStdString();
    check(peer->identity() == answerRow.host_identity.toStdString() &&
      peer->submitFeedback({targetRun, conversation, answerRow.run_revision,
        {wuwe::agent::learning::feedback_kind::negative, "concurrent rating"}}), "Peer rating failed");
    click("saveFeedback");
    until([&] { return !ui->savingFeedback() && rating->property("latest").toString().contains("concurrent rating"); },
      "Missing conflict notice");
    const auto conflicted = peer->readFeedback(targetRun, conversation);
    check(rating->property("visible").toBool() && ratingNote->property("text") == "keep this draft" &&
      conflicted && conflicted->value && conflicted->value->comment == "concurrent rating",
      "Conflict discarded the draft or overwrote the other rating");
    click("saveFeedback");
    until([&] { return !rating->property("visible").toBool(); }, "Rating did not save");
    check(ui->messages().last().toMap()["feedbackKind"] == "positive" &&
      ui->messages().last().toMap()["feedbackComment"] == "keep this draft" && server.requests.size() == countBeforeRating,
      "Rating changed the model conversation");
    ui->setDraftPrompt("review the proposal");
    ui->submit();
    until([&] { return panel->isVisible() && panel->property("confirming").toBool(); }, "Confirmation missing");
    check(ui->approvalText().isEmpty(), "Proposal became an approval");
    check(server.requests.back()["messages"].dump().find("keep this draft") == std::string::npos &&
      server.requests.back()["messages"].dump().find("concurrent rating") == std::string::npos,
      "Local feedback leaked into the next model request");
    click("reviseInteraction");
    auto changes = findVisible(findVisible, panel, "proposalChanges");
    check(changes && !submitAnswer->isEnabled() && changes->setProperty("text", "Only save the first index") &&
      submitAnswer->isEnabled(), "Revision must require instructions");
    click("sendInteraction");
    until([&] { return !ui->running(); }, "Revision did not resume");
    check(server.requests.back()["messages"].back().dump().find("Only save the first index") != std::string::npos,
      "Revision did not reach the model");
    ui->setDraftPrompt("review the draft");
    ui->submit();
    until([&] { return panel->isVisible() && panel->property("reviewing").toBool(); }, "Draft review missing");
    auto correction = findVisible(findVisible, panel, "feedback-correction");
    auto note = findVisible(findVisible, panel, "feedbackComment");
    check(correction && QMetaObject::invokeMethod(correction, "clicked") && !submitAnswer->isEnabled() &&
      note && note->setProperty("text", "Use the original dates") && submitAnswer->isEnabled(), "Draft review lost input");
    click("sendInteraction");
    until([&] { return !ui->running(); }, "Draft review did not resume");
    check(server.requests.back()["messages"].back().dump().find("Use the original dates") != std::string::npos,
      "Requested feedback did not reach the model");
    check(!ui->createSession().isEmpty(), "Cannot start model-selected Skill conversation");
    for (const auto& value : skills.items()) {
      const auto item = value.toMap();
      if (item["command"] == "review")
        check(skills.setModelSelectable(item["id"].toString(), item["revision"].toString(), true).isEmpty(), "Allow review");
    }
    const auto beforeChoice = server.requests.size();
    ui->setDraftPrompt("inspect the changes");
    ui->submit();
    until([&] { return !ui->running(); }, "Model-selected Skill did not finish");
    check(ui->status() == "completed" && server.requests.size() == beforeChoice + 2 &&
      server.requests[beforeChoice]["tools"].dump().find("activate_skill") != std::string::npos &&
      server.requests[beforeChoice]["messages"].dump().find("Review the requested code") == std::string::npos &&
      server.requests.back()["messages"].back().at("role") == "tool" &&
      server.requests.back()["messages"].back().at("content").get<std::string>().starts_with("review\n\nReview the requested code") &&
      ui->contextUsage()["last"].toMap()["skillNames"].toList().size() == 1,
      "Model-selected Skill or context details missing");
    const auto choiceUsage = ui->contextUsage();
    const auto choiceRound = choiceUsage["last"].toMap();
    check(choiceRound["skillToolTokens"].toInt() > 0 && choiceUsage["used"].toInt() ==
      choiceUsage["history"].toInt() + choiceRound["system"].toInt() + choiceRound["tools"].toInt() +
      choiceRound["mcp"].toInt() - choiceRound["skillToolTokens"].toInt(), "Skill tools counted twice");
    check(!ui->createSession().isEmpty(), "Cannot start plan conversation");
    ui->setDraftPrompt("/plan checklist only");
    ui->submit();
    until([&] { return !ui->running(); }, "Plan-only request did not finish");
    check(ui->status() == "completed" && server.requests.back().value("tools", json::array()).empty(),
      "Plan-only Skill advertised tools");
    const auto beforePlan = server.requests.size();
    ui->setDraftPrompt("checklist fixture");
    ui->submit();
    until([&] { return !ui->running(); }, "Checklist request did not finish");
    check(server.requests.size() == beforePlan + 3 && ui->status() == "completed", "Expected start, early answer and correction");
    check(!ui->messages().at(2).toMap()["taskPlan"].toMap().isEmpty(), "Plan missing from original prompt");
    until([&] { return findVisible(findVisible, chat, "agentTaskPlan"); }, "Checklist not visible");
    auto* plan = findVisible(findVisible, chat, "agentTaskPlan");
    auto* firstStep = plan ? findVisible(findVisible, plan, "taskPlanStep0") : nullptr;
    check(firstStep && firstStep->property("status") == "unfinished" &&
      findVisible(findVisible, plan, "taskPlanStep1"), "Incomplete plan not shown in transcript");
    auto* summary = findVisible(findVisible, plan, "taskPlanSummary");
    check(summary && QMetaObject::invokeMethod(summary, "clicked") && !plan->property("expanded").toBool(),
      "Plan collapse failed");
    check_approval_keys(window, *ui);
    return 0;
  }
  catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
