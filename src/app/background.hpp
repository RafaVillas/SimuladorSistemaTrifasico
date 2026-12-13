#pragma once
#include <QtConcurrent/QtConcurrentRun>
#include <QtCore/QFutureWatcher>
#include <QtWidgets/QtWidgets>
#include <exception>
#include <optional>

// El trabajo recibe una copia de la red y no captura objetos de la interfaz.
// Una única operación por ventana. Cancelar descarta el resultado incluso si
// el solucionador aún está terminando su factorización.
namespace background {
template<class Work> auto calculate(QWidget *owner, Work work) {
    using Value = std::invoke_result_t<Work>;
    struct Result {
        std::optional<Value> value;
        std::exception_ptr error;
    };
    auto result=std::make_shared<Result>();
    QFutureWatcher<void> watcher;
    QEventLoop wait;
    QProgressDialog progress("Calculando la red…", "Cancelar", 0, 0, owner);
    progress.setWindowTitle("Simulador trifásico");
    progress.setWindowModality(Qt::ApplicationModal);
    QTimer delay;
    delay.setSingleShot(true);
    QObject::connect(&delay,&QTimer::timeout,&wait,&QEventLoop::quit);
    QObject::connect(&progress,&QProgressDialog::canceled,&wait,&QEventLoop::quit);
    QObject::connect(&watcher,&QFutureWatcher<void>::finished,&wait,&QEventLoop::quit);
    watcher.setFuture(QtConcurrent::run([result,work=std::move(work)]() mutable {
        try { result->value.emplace(work()); }
        catch (...) { result->error=std::current_exception(); }
    }));
    delay.start(180);
    if (!watcher.isFinished()) wait.exec(QEventLoop::ExcludeUserInputEvents);
    if (!watcher.isFinished()) {
        progress.show();
        if (!watcher.isFinished() && !progress.wasCanceled()) wait.exec();
    }
    if (!watcher.isFinished() || progress.wasCanceled())
        throw std::runtime_error("Cálculo cancelado. Se conserva el estado anterior.");
    watcher.waitForFinished();
    if (result->error) std::rethrow_exception(result->error);
    return std::move(result->value.value());
}
}
