#pragma once
static int checkEditor(Window &w,QApplication &app) {
    QFile::remove("editor-error.txt");
    w.show();
    app.processEvents();
    w.map->fit();
    app.processEvents();
    if (!w.grab().save("alimentadores.png"))
        return 17;
    auto campus = w.n;
    if (w.map->roots.size() != 5 || w.map->nodes.size() != w.items.size())
        return 18;
    auto &scene = w.map->sceneData;
    for (auto *node : w.map->nodes) {
        for (auto other : scene.items(node->sceneBoundingRect(), Qt::IntersectsItemBoundingRect)) {
            if (auto mark = dynamic_cast<feeder::Mark *>(other);
                mark && mark != node &&
                mark->sceneBoundingRect().intersects(node->sceneBoundingRect())) {
                qCritical() << "Colisión" << node->key << node->pos() << mark->key << mark->pos();
                return 19;
            }
        }
    }
    auto first = w.map->roots.front();
    w.applyFilter({first});
    if (w.map->nodes.contains(first) || w.n != campus)
        return 20;
    w.locate(first);
    if (w.selected != first || !w.map->nodes.contains(first))
        return 21;
    auto *board = w.map->viewport();
    auto hit = [&](S key) {
        QTest::mouseClick(board, Qt::LeftButton, {}, w.map->mapFromScene(w.map->nodes[key]->pos()));
    };
    auto count = w.n["loads"].size();
    w.map->fit();
    hit("loads/C1");
    if (w.selected != "loads/C1")
        return 22;
    QTest::keyClick(board, Qt::Key_D, Qt::ControlModifier);
    if (w.n["loads"].size() != count + 1 || w.historyTools.size() != 1)
        return 23;
    QTest::keyClick(board, Qt::Key_Delete);
    if (w.n != campus)
        return 24;
    w.choose("loads/C1");
    QTest::keyClick(board, Qt::Key_C, Qt::ControlModifier);
    w.choose("buses/B2");
    QTest::keyClick(board, Qt::Key_V, Qt::ControlModifier);
    if (w.n["loads"].back().at("bus") != 2)
        return 25;
    w.history(true);
    w.choose("buses/B2");
    QTest::keyClick(board, Qt::Key_R);
    if (w.n["loads"].size() != count + 1)
        return 26;
    w.history(true);
    w.choose("buses/B2");
    QTest::keyClick(board, Qt::Key_1, Qt::AltModifier);
    if (w.n["loads"].size() != count + 1)
        return 27;
    w.history(true);
    bool refused = false;
    try {
        w.repeat(0, 4);
    } catch (const NetworkError &) {
        refused = true;
    }
    if (!refused || w.n != campus)
        return 35;
    w.choose("segments/L1");
    w.duplicateNow();
    if (w.n["buses"].size() != campus["buses"].size() + 1 || w.n["loads"] != campus["loads"])
        return 28;
    w.remove();
    if (w.n != campus)
        return 29;
    w.choose("transformers/T4");
    w.duplicateNow();
    if (w.n["buses"].back()["v_ll"] != 400)
        return 30;
    w.history(true);
    w.choose("buses/B0");
    w.remove();
    if (w.n != campus || w.removeButton->isEnabled())
        return 31;
    w.choose("segments/L1");
    if (w.removeButton->isEnabled())
        return 36;
    w.choose("loads/C4");
    if (!w.removeButton->isEnabled())
        return 37;
    w.copyTool();
    w.choose("segments/L1");
    w.map->fit();
    app.processEvents();
    w.statusBar()->clearMessage();
    w.grab().save("red.png");
    auto layerBox = w.findChild<QComboBox *>("layer");
    layerBox->setCurrentIndex(2);
    w.applyFilter({"segments/L11", "segments/L7", "segments/L20"});
    w.map->fit();
    app.processEvents();
    w.grab().save("detalle-red.png");
    w.applyFilter({});
    layerBox->setCurrentIndex(0);
    w.historyTools.clear();
    w.renderRecent();
    w.undo.clear();
    w.redo.clear();
    w.dirty = false;
    w.selected = "transformers/T1";
    w.viewMode->setCurrentIndex(1);
    w.load(example(), false, true);
    w.canvas->fit();
    app.processEvents();
    if (!w.grab().save("unifilar.png"))
        return 2;
    {
        study::FlowDialog dialog(&w, w.sol, "L3");
        if (!dialog.check())
            return 13;
    }
    w.connections(true);
    if (w.warning("segments/L2", 20).isEmpty() || w.warning("loads/C1", 1).isEmpty() ||
        !w.warning("segments/L2", 30).isEmpty() || w.warning("segments/L1", 20).isEmpty() ||
        w.warning("buses/B0", 10).isEmpty() || !w.warning("loads/C2", 20).isEmpty())
        return 14;
    auto initial = w.n;
    auto crowded = initial;
    for (auto it = w.items.begin(); it != w.items.end(); ++it)
        crowded["layout"][it.key().toStdString()] = {0, 0};
    w.load(crowded, false);
    auto clear = [&]() {
        for (auto a : w.items) {
            for (auto b : w.items)
                if (a != b &&
                    a->sceneBoundingRect().adjusted(-5, -5, 5, 5).intersects(b->sceneBoundingRect()))
                    return false;
            for (auto it = w.wires.begin(); it != w.wires.end(); ++it) {
                if (it.key() == a->key || w.parents[it.key()] == a->key)
                    continue;
                if (it.value()->path().intersects(a->sceneBoundingRect().adjusted(-4, -4, 4, 4)))
                    return false;
            }
        }
        return true;
    };
    if (!clear())
        return 15;
    for (auto a : w.items) {
        for (auto xy : {QPointF(1e5, 1e5), QPointF(-1e5, -1e5)}) {
            a->setPos(xy);
            if (!clear() || std::abs(a->y() - a->track) > 10)
                return 16;
        }
    }
    w.load(initial, false, true);
    w.choose("segments/L3");
    auto combo = w.findChild<QComboBox *>("layer");
    w.statusBar()->clearMessage();
    combo->setCurrentIndex(2);
    app.processEvents();
    w.grab().save("mapa.png");
    combo->setCurrentIndex(0);

    auto a = w.n;
    w.resize(1280, 720);
    app.processEvents();
    w.canvas->fit();
    app.processEvents();
    w.grab().save("compacta.png");
    auto spot = [&](S k, int dy = 0) {
        return w.canvas->mapFromScene(w.items[k]->pos() + QPointF(0, dy));
    };
    auto *view = w.canvas->viewport();
    QTest::mouseClick(view, Qt::LeftButton, {}, spot("loads/C2", 10));
    if (w.selected != "loads/C2")
        return 5;
    QTest::mousePress(view, Qt::LeftButton, {}, spot("loads/C2", -22));
    QTest::mouseMove(view, spot("buses/B20"));
    QTest::mouseRelease(view, Qt::LeftButton, {}, spot("buses/B20"));

    if (w.n["loads"][1]["bus"] != 20)
        return 3;
    w.history(true);
    if (w.n != a)
        return 4;
    w.choose("loads/C2");
    w.toggle->click();
    if (w.sol.loadPowers.at("C2") != Complex{})
        return 6;
    w.history(true);
    auto accept = [] {
        QTimer::singleShot(0, [] {
            if (auto d = dynamic_cast<QDialog *>(QApplication::activeModalWidget()))
                d->accept();
        });
    };
    accept();
    w.create("segments", 10);
    if (w.n["buses"].size() != 6)
        return 7;
    accept();
    w.create("loads", 31);
    if (w.n["loads"].size() != 3)
        return 8;
    accept();
    w.edit("transformers/T1");
    accept();
    w.edit("buses/B0");
    accept();
    w.create("transformers", 1);
    if (w.n["transformers"].size() != 2)
        return 11;
    accept();
    w.create("banks", 31);
    w.choose("segments/L2");
    accept();
    w.split();
    if (w.n["segments"].size() != 5)
        return 12;
    accept();
    w.edit("loads/C2");
    if (w.n["loads"][1]["model"] != "ZIP")
        return 9;
    QTemporaryDir dir;
    auto file = std::filesystem::path(dir.path().toStdWString()) / "red.json";
    saveNetwork(w.n, file);
    if (loadNetwork(file) != w.n)
        return 10;
    for (int i = 0; i < 13; i++)
        w.load(exampleNetwork(i), false);
    const auto guiThread=QThread::currentThread();
    if (!background::calculate(&w,[guiThread]{return QThread::currentThread()!=guiThread;})) return 43;
    w.load(phaseExample(),false,true);
    auto baseCase=w.n;
    auto lineKey=QString("segments/L1"), busKey=QString("buses/B1");
    w.choose(lineKey);
    const auto &pt=w.index.points.constFind(lineKey).value();
    if (!pt.neutral || std::abs(*pt.neutral-52.48639)>.001 || pt.high!=2 || pt.limiting!=3 ||
        !w.items[lineKey]->alert || !w.map->nodes[lineKey]->alert || !w.map->nodes[busKey]->detail.startsWith("CN 0.909"))
        return 44;
    auto *same=w.items[lineKey];
    for(int i=1;i<=7;++i) {
        w.phaseBox->setCurrentIndex(i);
        const QStringList pairs{"","AN","BN","CN","N","AB","BC","CA"};
        if(!w.map->nodes[busKey]->detail.startsWith(pairs[i]+" ") ||
           !w.items[busKey]->detail.startsWith(pairs[i]+" ") ||
           w.items[lineKey]!=same || w.n!=baseCase || w.selected!=lineKey)
            return 45;
    }
    w.phaseBox->setCurrentIndex(3);
    if(!w.items[lineKey]->detail.startsWith("C 52.5 A") || w.map->nodes[lineKey]->detail!="C 52.5 A") return 46;
    w.phaseBox->setCurrentIndex(0);
    w.canvas->fit();
    app.processEvents();
    w.grab().save("fase-c.png");
    bool correctBus=false;
    QTimer::singleShot(0,[&] {
        auto d=dynamic_cast<QDialog*>(QApplication::activeModalWidget());
        if(!d) return;
        auto t=d->findChild<QTableWidget*>("busResults");
        if(t && t->columnCount()==13 && t->rowCount()==2) {
            correctBus=t->item(0,0)->text()=="B1" && t->item(0,12)->text()=="CN"
                && std::abs(t->item(0,8)->data(Qt::DisplayRole).toDouble()-209.94555)<.001
                && std::abs(t->item(0,11)->data(Qt::DisplayRole).toDouble()-.9091)<.0001;
            d->grab().save("barras.png");
        }
        d->reject();
    });
    w.results();
    if(!correctBus) return 52;
    w.viewMode->setCurrentIndex(0);
    w.phaseBox->setCurrentIndex(1);
    if(!w.map->nodes[lineKey]->alert || !w.items[busKey]->alert) return 53;
    w.neutralPeak->click();
    if(w.selected!=lineKey) return 54;
    w.phaseBox->setCurrentIndex(0);
    w.map->fit();
    app.processEvents();
    w.grab().save("desbalance.png");
    QTimer::singleShot(0,[&] {
        if(auto d=dynamic_cast<QDialog*>(QApplication::activeModalWidget())) {
            d->grab().save("avisos.png");
            d->reject();
        }
    });
    w.openIssues();
    for(auto invalid:{0,1,2,3,4}) {
        auto bad=baseCase;
        if(invalid==0) bad["loads"][0]["v_nom"]="400 V";
        if(invalid==1) bad["schema_version"]=2.5;
        if(invalid==2) bad["segments"][0]["ampacity_a"]["a"]=-1;
        if(invalid==3) bad["layout"]["buses/B1"]={1};
        if(invalid==4) bad["loads"][0]["zip_p"]={1,2};
        try { w.load(bad); return 47; } catch(const NetworkError &) {}
        if(w.n!=baseCase || w.items[lineKey]!=same) return 48;
    }
    auto three=baseCase;
    three["conductors"]=3;
    three["loads"].clear();
    w.load(three,false);
    w.phaseBox->setCurrentIndex(1);
    if(w.items[busKey]->detail!="AN —") return 49;
    w.phaseBox->setCurrentIndex(4);
    if(w.map->nodes[lineKey]->detail!="Sin N") return 50;
    w.phaseBox->setCurrentIndex(0);
    // Validate the complete UI pipeline, including both scenes and lookup across hidden feeders.
    Json large = {{"name", "Red de prueba de 1000 barras"},
                  {"source", {{"v_ll", 12000}}},
                  {"buses", Json::array()},
                  {"segments", Json::array()}};
    for (int i = 0; i < 1000; ++i) {
        large["buses"].push_back({{"id", i}, {"v_ll", 12000}});
        if (!i)
            continue;
        auto line = editing::newSegment(i);
        line["from_bus"] = (i - 1) / 2;
        large["segments"].push_back(line);
    }
    large["loads"].push_back(
        {{"id", "fin"}, {"kind", "LN"}, {"bus", 999}, {"model", "Z"}, {"z", {{"a", {2500., 0.}}}}});
    w.viewMode->setCurrentIndex(0);
    w.load(large, false, true);
    app.processEvents();
    if (w.map->nodes.size() != 2000 || w.items.size() != 2000 || w.map->roots.size() != 2)
        return 32;
    const S last = "loads/fin";
    w.applyFilter({w.map->membership.value(last)});
    if (w.map->nodes.contains(last))
        return 33;
    bool found=false;
    QTimer::singleShot(0,[&]{
        auto dialog=dynamic_cast<QDialog *>(QApplication::activeModalWidget());
        if(!dialog) return;
        auto query=dialog->findChild<QLineEdit *>("issueQuery");
        auto table=dialog->findChild<QTableView *>("issueTable");
        if(query && table) {
            table->sortByColumn(3,Qt::AscendingOrder);
            dialog->grab().save("red-grande.png");
            query->setText("buses/B999");
            found=table->model()->rowCount()==1 && table->currentIndex().isValid();
            dialog->grab().save("diagnostico.png");
        }
        dialog->accept();
    });
    w.openIssues();
    if(!found || w.selected!="buses/B999" || !w.map->nodes.contains(last)) return 51;
    w.locate(last);
    if (w.selected != last || !w.map->nodes.contains(last) ||
        !w.map->viewport()->rect().contains(
            w.map->mapFromScene(w.map->nodes.value(last)->scenePos())))
        return 34;
    return 0;
}
