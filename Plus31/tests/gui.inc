// SPDX-License-Identifier: GPL-3.0-or-later
// 2026-12-30. Only compiled with CONFIG+=guitest. A loopback simulator owns all bytes.
#include <QTest>
#include <QElapsedTimer>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDirIterator>
#include <QJsonDocument>
#include <QJsonObject>
#define CHECK_GUI(condition) do { if(!(condition)) { qCritical()<<"GUI check"<<__LINE__<<#condition<<u->statusBar->currentMessage()<<w.log; return 1; } } while(0)
int testGui(Savestate2snesw &w,int port) {
    auto u=w.ui;
    auto pane=u->consoleSwitcher;
    auto view=u->savestateListView;
    auto rows=[&](){return w.saveStateModel->rowCount();};
    auto waitFor=[](std::function<bool()> condition) {
        QElapsedTimer t; t.start();
        do { QTest::qWait(10); if(condition()) return true; } while(t.elapsed()<14000);
        return false;
    };
    auto idle=[&]{return waitFor([&]{return !w.busy;});};
    auto saveScreen=[&](QString name){
        if(qEnvironmentVariableIsSet("GUI_CAPTURE")) {
            QTest::qWait(35);
            w.grab().save(name+".png");
        }
    };
    auto command=[](QString name) {
        QFile f(qEnvironmentVariable("PLUS31_TEST_SYNC")+"/"+name);
        if(!f.open(QIODevice::WriteOnly|QIODevice::NewOnly)) qFatal("sync file failed");
    };
    auto confirm=[](bool yes,QString required=QString()){
        QTimer::singleShot(20,[yes,required]{
            auto box=qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
            if(!box) qFatal("missing confirmation");
            if(box->defaultButton()!=box->button(QMessageBox::No) ||
               !box->text().contains(required)) qFatal("unsafe or unexpected confirmation");
            box->button(yes?QMessageBox::Yes:QMessageBox::No)->click();
        });
    };
    auto input=[](QString name){
        QTimer::singleShot(20,[name]{
            auto d=qobject_cast<QInputDialog*>(QApplication::activeModalWidget());
            if(!d) qFatal("missing name dialog");
            d->setTextValue(name);
            d->accept();
        });
    };
    auto name=[&](QString text){
        auto editor=view->findChild<QLineEdit*>();
        if(!editor || !editor->isVisible()) return false;
        editor->setText(text);
        QTest::keyClick(editor,Qt::Key_Return);
        QTest::qWait(40);
        return view->currentIndex().data().toString()==text && QFileInfo::exists(w.library.getSavestatePath(text)+".json");
    };
    w.activateWindow();
    CHECK_GUI(idle() && waitFor([&]{return !w.busy && !w.log.isEmpty();}));
    CHECK_GUI(w.connected.ok() && pane->port->value()==port && u->trainingTimer->isEnabled());
    CHECK_GUI(w.directMode->isVisible() && !w.directMode->isChecked());
    CHECK_GUI(!u->actionMake_a_savestate->autoRepeat() && !u->actionSave_a_savestate->autoRepeat()
              && !u->actionReload_last_savestate->autoRepeat());
    const int slot=qEnvironmentVariableIntValue("PLUS31_GUI_DIRECT_SLOT");
    const bool options=qEnvironmentVariableIntValue("PLUS31_GUI_OPTIONS")!=0;
    auto optionButton=w.findChild<QPushButton*>("optionsButton");
    CHECK_GUI(optionButton && optionButton->isVisible() && optionButton->isEnabled());
    // Exercise the real modal dialog. Check the previous values on every open,
    // including right after Cancel, without trusting only the in-memory state.
    QString oldSave="always",oldLoad="first";
    bool oldRemember=false;
    auto chooseOptions=[&](QString save,QString load,bool remember,bool accept=true){
        if(!optionButton->isEnabled() || !optionButton->isVisible()) return false;
        bool opened=false;
        QTimer openDialog;
        openDialog.setSingleShot(true);
        QObject::connect(&openDialog,&QTimer::timeout,&w,[&]{
            auto d=qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if(!d || d->objectName()!="optionsDialog") qFatal("missing options dialog");
            auto s=d->findChild<QComboBox*>("saveConfirmation");
            auto l=d->findChild<QComboBox*>("loadConfirmation");
            auto r=d->findChild<QCheckBox*>("rememberDirectMode");
            auto buttons=d->findChild<QDialogButtonBox*>();
            if(!s || !l || !r || !buttons || s->findData(save)<0 || l->findData(load)<0 ||
               s->currentData().toString()!=oldSave || l->currentData().toString()!=oldLoad ||
               r->isChecked()!=oldRemember) qFatal("unexpected option choices");
            if(!accept && qEnvironmentVariableIsSet("GUI_CAPTURE"))
                d->grab().save("options.png");
            if(save=="always" && load=="first" && !remember) {
                auto reset=buttons->button(QDialogButtonBox::RestoreDefaults);
                if(!reset) qFatal("missing reset");
                reset->click();
            } else {
                s->setCurrentIndex(s->findData(save));
                l->setCurrentIndex(l->findData(load));
                if(r->isChecked()!=remember) r->click();
            }
            if(s->currentData().toString()!=save || l->currentData().toString()!=load ||
               r->isChecked()!=remember) qFatal("choice not applied");
            auto button=buttons->button(accept?QDialogButtonBox::Save:QDialogButtonBox::Cancel);
            if(!button || !button->isEnabled()) qFatal("missing save or cancel");
            opened=true;
            button->click();
        });
        openDialog.start(25);
        optionButton->click();
        if(!opened || QApplication::activeModalWidget() || w.busy) return false;
        if(accept) { oldSave=save; oldLoad=load; oldRemember=remember; }
        QSettings ini(w.settings.fileName(),QSettings::IniFormat);
        ini.sync();
        return ini.status()==QSettings::NoError &&
            ini.value("confirmation/save","always").toString()==oldSave &&
            ini.value("confirmation/load","first").toString()==oldLoad &&
            ini.value("startup/rememberDirectMode",false).toBool()==oldRemember &&
            (!oldRemember || ini.value("startup/directMode",false).toBool()==w.directMode->isChecked());
    };
    // A synchronous pre-action dialog would run a nested Qt event loop.
    auto withoutQuestion=[&](std::function<void()> invoke){
        QTimer unexpected;
        QObject::connect(&unexpected,&QTimer::timeout,&w,[]{
            if(qobject_cast<QMessageBox*>(QApplication::activeModalWidget()))
                qFatal("suppressed confirmation still appeared");
        });
        unexpected.start(30);
        invoke();
        return w.busy && !optionButton->isEnabled();
    };
    if(options) CHECK_GUI(chooseOptions("never","never",true,false));
    // Configured root does not exist. Scanning, including a reconnect, is not a request to create it.
    const auto tempRoot=QFileInfo(w.settings.fileName()).absolutePath();
    const QString configured=tempRoot+"/Savestates";
    CHECK_GUI(w.gamesFolder==configured && !QFileInfo::exists(configured));
    CHECK_GUI(!u->gameComboBox->count() && w.folder.isEmpty() && !rows());
    CHECK_GUI(!u->addSaveStatePushButton->isEnabled() && !u->saveSaveStatePushButton->isEnabled());
    QTest::qWait(85);
    w.scan();
    CHECK_GUI(idle() && w.connected.ok() && !QFileInfo::exists(configured));
    CHECK_GUI(w.savePad->currentData().toInt()==2 && w.slotPad->currentData().toInt()==2);

    // Use the original hierarchy without a ROM hash folder, .plus31-game or .json sidecars.
    const auto browseRoot=tempRoot+"/Previous";
    const QString legacy="旧版ゲーム 1.1";
    const auto nested=browseRoot+"/"+legacy+"/Extra Stages/後半";
    CHECK_GUI(QDir().mkpath(nested+"/ScreenShots"));
    for(const auto &dir:QStringList{"SNESClassic","USB2Snes","NWAccess",".Plus31-Recycle"})
        CHECK_GUI(QDir().mkpath(browseRoot+"/"+dir));
    const auto writeFile=[](const QString &filename,const QByteArray &data){
        QFile out(filename);
        return out.open(QIODevice::WriteOnly|QIODevice::NewOnly) && out.write(data)==data.size() && out.flush();
    };
    QByteArray original(Plus31::size,'Z');
    for(int i=0;i<original.size();++i) original[i]=char(i&255);
    CHECK_GUI(writeFile(nested+"/EX-1.svt",original) && writeFile(nested+"/EX-8.1.svt",original));
    CHECK_GUI(writeFile(nested+"/svt2snesordersave.txt","EX-8.1.svt\nEX-1.svt\n"));
    CHECK_GUI(writeFile(browseRoot+"/"+legacy+"/gameinfos.txt","[_]\ngame=Legacy\n"));
    const auto pairPath=browseRoot+"/"+legacy+"/Extra Stages/Plus31.svt";
    const auto legacyMeta=QJsonDocument(QJsonObject{
        {"format","plus31-1"},{"firmware","3.1"},{"game",w.connected.gameId},
        {"path",w.connected.path},{"core",w.connected.core},{"size",Plus31::size},
        {"sha256",Plus31::sha(original)},{"savedUtc","2026-12-28T00:00:00Z"}
    }).toJson();
    CHECK_GUI(writeFile(pairPath,original) && writeFile(pairPath+".json",legacyMeta));
    const auto contents=[](const QString &root){
        QMap<QString,QByteArray> tree;
        QDirIterator it(root,QDir::AllEntries|QDir::Hidden|QDir::NoDotAndDotDot,QDirIterator::Subdirectories);
        while(it.hasNext()){
            auto path=it.next();
            QFile f(path);
            tree[path]=it.fileInfo().isDir()?QByteArray("dir"):f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();
        }
        return tree;
    };
    // Explicit New Game creates the root and a named directory only.
    const QString gameName=slot?"Mario and Wario":"Yoshi Island";
    CHECK_GUI(u->newGamePushButton->isEnabled());
    input(gameName);
    u->newGamePushButton->click();
    const auto gameDir=configured+"/"+gameName;
    CHECK_GUI(w.folder==gameName && w.bound.isEmpty() && w.group.isEmpty() && !rows());
    CHECK_GUI(QFileInfo(gameDir).isDir() && contents(gameDir).isEmpty() && contents(configured).size()==1);
    QTest::qWait(85);
    w.scan();
    CHECK_GUI(idle() && w.connected.ok() && w.folder==gameName && contents(configured).size()==1);
    const auto before=contents(browseRoot);
    w.setRoot(browseRoot);
    CHECK_GUI(!w.busy && w.gamesFolder==browseRoot && u->gameComboBox->count()==1);
    w.loadGames(legacy);
    CHECK_GUI(w.folder==legacy && w.bound.isEmpty() && w.repStateModel->rowCount()==1);
    const auto originalTop=w.repStateModel->index(0,0);
    const auto originalChild=w.repStateModel->index(0,0,originalTop);
    CHECK_GUI(originalChild.isValid() && !w.repStateModel->rowCount(originalChild));
    u->categoryTreeView->setCurrentIndex(originalTop);
    QByteArray raw;
    CHECK_GUI(rows()==1 && w.activeCategory() && w.library.retrieve("Plus31",raw).isEmpty() && raw==original);
    u->categoryTreeView->setCurrentIndex(originalChild);
    CHECK_GUI(w.group==nested && rows()==2 && w.library.names().value(0)=="EX-8.1"
              && w.library.names().value(1)=="EX-1");
    CHECK_GUI(u->addSaveStatePushButton->isEnabled() && u->saveSaveStatePushButton->isEnabled());
    CHECK_GUI(!w.library.retrieve("EX-8.1",raw).isEmpty() && raw.isEmpty());
    QTest::qWait(85);
    w.scan();
    CHECK_GUI(idle() && w.connected.ok() && w.folder==legacy && w.group==nested && rows()==2);
    CHECK_GUI(contents(browseRoot)==before && contents(configured).size()==1);
    // Old Plus31 64-hex folders must stay readable but are never made by connecting.
    const QString legacyRoot=tempRoot+"/oldStates";
    const QString id=w.connected.gameId;
    CHECK_GUI(QDir().mkpath(legacyRoot+"/"+id+"/Practice"));
    CHECK_GUI(QFile::copy(pairPath,legacyRoot+"/"+id+"/Practice/Old.svt"));
    CHECK_GUI(QFile::copy(pairPath+".json",legacyRoot+"/"+id+"/Practice/Old.svt.json"));
    const auto beforeOld=contents(legacyRoot);
    w.setRoot(legacyRoot);
    CHECK_GUI(w.bound==id && w.activeCategory() && rows()==1);
    CHECK_GUI(w.library.retrieve("Old",raw).isEmpty() && raw==original);
    CHECK_GUI(contents(legacyRoot)==beforeOld);
    QTest::qWait(100); // Allow the read-only monitor to finish connecting before the simulated disconnect.
    w.reset();
    w.setRoot(browseRoot);
    CHECK_GUI(!w.connected.ok() && w.folder==legacy && w.group==nested && rows()==2);
    CHECK_GUI(!u->addSaveStatePushButton->isEnabled() && contents(browseRoot)==before);
    w.scan();
    CHECK_GUI(idle() && w.connected.ok());
    w.setRoot(configured);
    CHECK_GUI(!w.busy && w.gamesFolder==configured && !rows() && u->gameComboBox->count()==1);
    w.loadGames(gameName);
    CHECK_GUI(w.folder==gameName && w.bound.isEmpty() && w.group.isEmpty());
    CHECK_GUI(!u->addSaveStatePushButton->isEnabled() && u->actionAddCategory->isEnabled());
    input("Practice");
    u->actionAddCategory->trigger();
    CHECK_GUI(w.group==gameDir+"/Practice" && rows()==0 && u->addSaveStatePushButton->isEnabled());
    CHECK_GUI(!QFileInfo::exists(configured+"/"+w.connected.gameId) && !QFileInfo::exists(gameDir+"/.plus31-game"));
    if(slot>0) {
        CHECK_GUI(w.connected.core=="SNES" && w.directMode->isEnabled() && rows()==0);
        CHECK_GUI(!w.settings.contains("directMode"));
        w.directMode->click();
        CHECK_GUI(w.directMode->isChecked() && u->statusBar->currentMessage().contains("直接操作"));
        CHECK_GUI(w.savePad->isEnabled() && w.slotPad->isEnabled() && w.savePad->isVisible() && w.slotPad->isVisible());
        w.savePad->setCurrentIndex(1);
        CHECK_GUI(w.savePad->currentData().toInt()==1 && w.slotPad->currentData().toInt()==2);
        w.slotPad->setCurrentIndex(1);
        CHECK_GUI(w.savePad->currentData().toInt()==1 && w.slotPad->currentData().toInt()==1);
        w.savePad->setCurrentIndex(0);
        CHECK_GUI(w.savePad->currentData().toInt()==2 && w.slotPad->currentData().toInt()==1);
        w.slotPad->setCurrentIndex(0);
        CHECK_GUI(w.slotPad->currentData().toInt()==2);
        CHECK_GUI(pane->usb.romPatchedLabel->text().endsWith("#"+QString::number(slot)));
        w.connected.direct=true; w.connected.restored=false; w.updateActions();
        CHECK_GUI(!u->addSaveStatePushButton->isEnabled() && !u->actionSave_a_savestate->isEnabled());
        w.on_saveSaveStatePushButton_clicked();
        CHECK_GUI(!w.busy && u->statusBar->currentMessage().contains("接続確認"));
        w.connected.direct=false; w.updateActions(); w.showMode();
        const auto ports=qEnvironmentVariable("PLUS31_GUI_PORTS","22");
        const auto profile=qEnvironmentVariable("PLUS31_GUI_PADSELECT","ok");
        w.savePad->setCurrentIndex(w.savePad->findData(ports.at(0).digitValue()));
        w.slotPad->setCurrentIndex(w.slotPad->findData(ports.at(1).digitValue()));
        CHECK_GUI(w.settings.value("savePad").toInt()==ports.at(0).digitValue());
        CHECK_GUI(w.settings.value("slotPad").toInt()==ports.at(1).digitValue());
        saveScreen("direct-init");
        QString failure;
        QTimer detectFault;
        QObject::connect(&detectFault,&QTimer::timeout,&w,[&]{
            auto box=qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
            if(box && box->icon()==QMessageBox::Critical){
                failure=box->text();
                box->accept();
            }
        });
        detectFault.start(30);
        auto sync=[&](QString event){
            command(event);
            const QString path=qEnvironmentVariable("PLUS31_TEST_SYNC")+"/"+event;
            return waitFor([&]{return !QFileInfo::exists(path);});
        };
        auto activate=[&]{
            w.activateWindow();
            view->setFocus();
            return waitFor([&]{return w.isActiveWindow();});
        };
        auto done=[&]{return idle() && failure.isEmpty() && w.connected.ok() &&
                           w.connected.direct && w.connected.restored && w.connected.slot==slot;};
        confirm(false,"SD カードの4番に上書き");
        u->addSaveStatePushButton->click();
        CHECK_GUI(!w.busy && rows()==0 && activate());
        if(options) {
            CHECK_GUI(chooseOptions("never","first",true) && activate());
            CHECK_GUI(withoutQuestion([&]{QTest::keyClick(view,Qt::Key_F9);}));
        } else {
            confirm(true,"SD カードの4番に上書き");
            QTest::keyClick(view,Qt::Key_F9);
        }
        CHECK_GUI(w.busy && !w.waiting && !w.directMode->isEnabled() &&
                  !u->actionMake_a_savestate->isEnabled() && !w.close());
        QTest::keyClick(&w,Qt::Key_Escape);
        if(profile=="mode2" && slot!=4) {
            CHECK_GUI(idle() && !failure.isEmpty() && !w.connected.ok() && !rows());
            CHECK_GUI(w.log.contains("PADSELECT_SLOT=UNAVAILABLE") && w.log.contains("DIRECT_RESULT=STOP")
                      && w.log.contains(failure) && !w.log.contains("PADSELECT_SLOT=P2SLOT01"));
            CHECK_GUI(!u->addSaveStatePushButton->isEnabled() && pane->diag->isEnabled());
            CHECK_GUI(w.savePad->currentData().toInt()==2 && w.slotPad->currentData().toInt()==2);
            qInfo()<<"PASS: legacy PadSelect 2P F9 stopped with unavailable slot diagnostics. Slot"<<slot;
            return 0;
        }
        CHECK_GUI(!w.cancel && done() && rows()==1 && name("練習 A"));
        if(profile=="mode2-slots") CHECK_GUI(w.log.contains("PADSELECT_SLOT=P2SLOT01"));
        CHECK_GUI(sync("sceneB"));
        if(options) CHECK_GUI(chooseOptions("always","never",true));
        confirm(true,"SD カードの4番に上書き");
        u->addSaveStatePushButton->click();
        CHECK_GUI(done() && rows()==2 && name("練習 B"));
        view->setCurrentIndex(w.saveStateModel->index(0,0));
        if(options) {
            CHECK_GUI(activate() && withoutQuestion([&]{QTest::keyClick(view,Qt::Key_F5);}));
        } else {
            confirm(false,"今のプレイ状況");
            u->loadStatePushButton->click();
            CHECK_GUI(!w.busy && w.directConfirmed.isEmpty() && activate());
            confirm(true,"今のプレイ状況");
            QTest::keyClick(view,Qt::Key_F5);
        }
        CHECK_GUI(w.busy && !view->isEnabled() && !w.waiting && !u->actionReload_last_savestate->isEnabled());
        CHECK_GUI(done() && (options || !w.directConfirmed.isEmpty()) && w.pendingName=="練習 A");
        auto clock=u->trainingTimer->findChild<QLabel*>("mainClock");
        CHECK_GUI(clock && clock->toolTip().contains("PC"));
        saveScreen("direct-load");
        if(options) {
            CHECK_GUI(chooseOptions("always","always",true));
            confirm(false,"今のプレイ状況");
            u->loadStatePushButton->click();
            CHECK_GUI(!w.busy && activate());
            confirm(true,"今のプレイ状況");
        } else CHECK_GUI(activate());
        QTest::keyClick(view,Qt::Key_F5);
        CHECK_GUI(w.busy && done() && w.pendingName=="練習 A");
        CHECK_GUI(activate());
        QTest::keyClick(view,Qt::Key_F7);
        CHECK_GUI(done() && rows()==3 && name("実機の4番"));
        QByteArray actual,expected;
        CHECK_GUI(w.library.retrieve("実機の4番",actual).isEmpty());
        CHECK_GUI(w.library.retrieve(slot==4?"練習 A":"練習 B",expected).isEmpty() && actual==expected);
        if(slot==4) {
            w.begin(Plus31::Action::PullSD);
            CHECK_GUI(idle() && w.connected.ok() && rows()==4 && name("SD の4番"));
            CHECK_GUI(w.library.retrieve("SD の4番",actual).isEmpty());
            CHECK_GUI(w.library.retrieve("練習 B",expected).isEmpty() && actual==expected);
        }
        const auto pt=view->visualRect(w.saveStateModel->index(1,0)).center();
        QTest::mouseClick(view->viewport(),Qt::LeftButton,Qt::NoModifier,pt);
        if(options) confirm(true,"今のプレイ状況");
        QTest::mouseDClick(view->viewport(),Qt::LeftButton,Qt::NoModifier,pt);
        CHECK_GUI(w.busy && done() && w.pendingName=="練習 B");
        if(options) CHECK_GUI(chooseOptions("never","never",true));
        w.directMode->click();
        if(options) CHECK_GUI(!w.settings.value("startup/directMode",true).toBool());
        CHECK_GUI(!w.directMode->isChecked() && w.directConfirmed.isEmpty());
        w.directMode->click();
        if(options) CHECK_GUI(w.settings.value("startup/directMode",false).toBool());
        CHECK_GUI(sync("pad2-off") && activate());
        // A real direct-mode failure must still display the critical message.
        if(options) {
            CHECK_GUI(withoutQuestion([&]{QTest::keyClick(view,Qt::Key_F5);}));
        } else {
            confirm(true,"今のプレイ状況");
            QTest::keyClick(view,Qt::Key_F5);
        }
        CHECK_GUI(idle() && !failure.isEmpty() && !w.connected.ok() && w.directMode->isChecked());
        CHECK_GUI(!u->loadStatePushButton->isEnabled() && pane->diag->isEnabled());
        CHECK_GUI(w.log.contains("DIRECT_RESULT=STOP") && w.log.contains(failure));
        QTimer::singleShot(30,[]{
            auto d=qobject_cast<QDialog*>(QApplication::activeModalWidget());
            auto copy=d?d->findChild<QPushButton*>("copyLog"):nullptr;
            if(!copy) qFatal("diagnostic copy missing");
            copy->click();
            d->accept();
        });
        pane->diag->click();
        const QString history=QApplication::clipboard()->text();
        CHECK_GUI(history.contains("Make savestate / F9") && history.contains("Load savestate / F5")
                  && history.contains("Save savestate / F7") && history.contains(failure));
        if(profile=="mode2-slots") {
            CHECK_GUI(history.contains("PADSELECT_SLOT=P2SLOT01"));
            CHECK_GUI(w.savePad->currentData().toInt()==2 && w.slotPad->currentData().toInt()==2);
        }
        CHECK_GUI(!w.settings.contains("directMode"));
        if(options) {
            CHECK_GUI(chooseOptions("always","first",false));
            qInfo()<<"PASS: options cancel, silent F9, F9 enabled with silent F5, every F5 incl. double-click, "
                     "remember mode, suppressed confirmations with critical error still visible, restore defaults";
            return 0;
        }
        qInfo()<<"PASS: default 2P, independent 1P/2P selectors, opt-in, F9 consent twice, no Esc or close interruption, F5 consent, repeated F5,"
                  " F7, double-click, original slot, no fallback on disabled 2P, full error copy. Slot"<<slot<<profile;
        return 0;
    }
    CHECK_GUI(!w.directMode->isEnabled() && w.connected.core=="Super FX");
    CHECK_GUI(w.log.contains("phase=init") && w.log.contains("ready=0") && w.connected.menuEnabled);
    CHECK_GUI(u->addSaveStatePushButton->isEnabled() && !u->loadStatePushButton->isEnabled());
    CHECK_GUI(w.group.endsWith("/Practice") && w.folder==gameName && w.bound.isEmpty());
    w.activateWindow();
    view->setFocus();
    CHECK_GUI(waitFor([&]{return w.isActiveWindow();}));
    saveScreen("classic-init");
    u->addSaveStatePushButton->click();
    CHECK_GUI(waitFor([&]{ return w.waiting; }));
    CHECK_GUI(!u->actionSave_a_savestate->isEnabled() && !view->isEnabled());
    QTest::keyClick(&w,Qt::Key_Escape);
    CHECK_GUI(idle() && rows()==0 && w.connected.ok());
    QTest::keyClick(&w,Qt::Key_F9);
    CHECK_GUI(waitFor([&]{return w.waiting;}));
    saveScreen("classic-wait");
    command("saveA");
    CHECK_GUI(idle() && rows()==1 && name("1-1 入り口"));
    CHECK_GUI(w.connected.saveEvent && w.log.contains("Make armed"));
    command("saveB");
    QTest::keyClick(&w,Qt::Key_F7);
    CHECK_GUI(idle() && rows()==2 && name("1-1 中間"));
    for(int i=3;i<=6;++i) {
        command("save"+QString::number(i));
        u->saveSaveStatePushButton->click();
        CHECK_GUI(idle() && rows()==i && name("EX-"+QString::number(i)));
    }
    u->upSavePushButton->click();
    CHECK_GUI(view->currentIndex().row()==4);
    u->downSavePushButton->click();
    CHECK_GUI(view->currentIndex().row()==5);
    u->renameSavePushButton->click();
    CHECK_GUI(name("EX-6.1"));
    auto top=w.repStateModel->index(0,0);
    w.indexCatUnderMenu=top;
    input("第1区間");
    u->actionAddSubCategory->trigger();
    CHECK_GUI(w.group.endsWith("/Practice/第1区間") && rows()==0);
    w.indexCatUnderMenu=QModelIndex();
    w.begin(Plus31::Action::PullSD);
    CHECK_GUI(idle() && rows()==1 && name("SD 4番"));
    u->categoryTreeView->setCurrentIndex(top);
    CHECK_GUI(rows()==6);
    view->setCurrentIndex(w.saveStateModel->index(0,0));
    saveScreen("classic-ready");
    confirm(false);
    u->loadStatePushButton->click();
    CHECK_GUI(!w.busy && w.confirmed.isEmpty());
    w.activateWindow();
    view->setFocus();
    CHECK_GUI(waitFor([&]{return w.isActiveWindow();}));
    CHECK_GUI(u->actionReload_last_savestate->isEnabled());
    if(options) {
        CHECK_GUI(chooseOptions("always","never",false));
        w.activateWindow();
        view->setFocus();
        CHECK_GUI(waitFor([&]{return w.isActiveWindow();}));
        CHECK_GUI(withoutQuestion([&]{QTest::keyClick(view,Qt::Key_F5);}));
    } else {
        confirm(true);
        QTest::keyClick(view,Qt::Key_F5);
    }
    CHECK_GUI(w.busy && !u->actionMake_a_savestate->isEnabled() && !u->actionReload_last_savestate->isEnabled());
    CHECK_GUI(idle() && w.log.contains("PUT started = yes") && u->statusBar->currentMessage().contains("Start+L"));
    saveScreen("classic-load");
    auto second=w.saveStateModel->index(1,0);
    auto pt=view->visualRect(second).center();
    QTest::mouseClick(view->viewport(),Qt::LeftButton,Qt::NoModifier,pt);
    auto doubleClick=[&]{ QTest::mouseDClick(view->viewport(),Qt::LeftButton,Qt::NoModifier,pt); };
    if(options) CHECK_GUI(withoutQuestion(doubleClick));
    else doubleClick();
    CHECK_GUI(w.busy && idle() && w.connected.ok() && w.pendingName=="1-1 中間");
    view->setCurrentIndex(w.saveStateModel->index(5,0));
    if(options) {
        CHECK_GUI(chooseOptions("always","first",false));
        confirm(true);
    }
    u->loadStatePushButton->click();
    CHECK_GUI(w.busy && idle() && w.log.contains("PUT started = yes") && w.pendingName=="EX-6.1");
    pane->scan->click();
    CHECK_GUI(idle() && rows()==6 && w.library.names().last()=="EX-6.1");
    if(options) CHECK_GUI(chooseOptions("never","never",false));
    view->setCurrentIndex(w.saveStateModel->index(1,0));
    confirm(true);
    u->deleteSavePushButton->click();
    CHECK_GUI(rows()==5 && !QFileInfo::exists(w.group+"/1-1 中間.svt.json"));
    top=w.repStateModel->index(0,0);
    auto child=w.repStateModel->index(0,0,top);
    u->categoryTreeView->setCurrentIndex(child);
    CHECK_GUI(rows()==1);
    w.indexCatUnderMenu=child;
    confirm(true);
    u->actionRemoveCategory->trigger();
    CHECK_GUI(rows()==5 && !QFileInfo::exists(w.group+"/第1区間"));
    input("YI training");
    u->newGamePushButton->click();
    CHECK_GUI(rows()==0 && w.folder=="YI training" && w.bound.isEmpty() && w.group.isEmpty());
    CHECK_GUI(contents(configured+"/YI training").isEmpty() && !QFileInfo::exists(configured+"/"+w.connected.gameId));
    u->gameComboBox->setCurrentIndex(u->gameComboBox->findData(gameName));
    CHECK_GUI(rows()==5 && w.library.names().first()=="1-1 入り口");
    pane->port->setValue(1);
    CHECK_GUI(!u->saveSaveStatePushButton->isEnabled() && !u->loadStatePushButton->isEnabled() && !w.connected.ok());
    w.setRoot(browseRoot);
    w.loadGames(legacy);
    auto oldTop=w.repStateModel->index(0,0);
    u->categoryTreeView->setCurrentIndex(w.repStateModel->index(0,0,oldTop));
    CHECK_GUI(w.folder==legacy && w.group==nested && rows()==2 && contents(browseRoot)==before);
    CHECK_GUI(!w.busy && !w.connected.ok() && !u->addSaveStatePushButton->isEnabled());
    if(options) {
        CHECK_GUI(chooseOptions("always","first",false));
        qInfo()<<"PASS: silent manual F5 and double-click, restore first prompt, delete and recycle still confirm";
        return 0;
    }
    qInfo()<<"PASS: no folders on reconnect, plain folders and ordered raw .svt browse offline, Plus31 pairs accepted, raw transfer blocked,"
             " no sidecars on browse, explicit New Game and category, original UI, startup, F9/Esc, F7, F5 confirmation, double-click, six states, order, rename, nested tree, SD import, recycle, New Game, port change";
    return 0;
}
