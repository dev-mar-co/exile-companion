// Stands in for the game in the tests: a window with the same title which, as
// the game does, copies an item when it receives Ctrl+C. Every key it gets is
// reported on stdout, so that a test can tell exactly what reached it. Presses
// and releases go to stderr, to tell which keys the game believes are down.
#include <QApplication>
#include <QClipboard>
#include <QFile>
#include <QKeyEvent>
#include <QWidget>

class FakeGame final : public QWidget {
public:
    explicit FakeGame(const QString &itemFile) : m_itemFile(itemFile)
    {
        setWindowTitle(QStringLiteral("Path of Exile 2"));
        setStyleSheet(QStringLiteral("background: #101418"));
    }

protected:
    void keyReleaseEvent(QKeyEvent *event) override
    {
        if (!event->isAutoRepeat())
            std::fprintf(stderr, "-%d\n", int(event->nativeScanCode()));
    }
    void keyPressEvent(QKeyEvent *event) override
    {
        if (!event->isAutoRepeat())
            std::fprintf(stderr, "+%d\n", int(event->nativeScanCode()));
        const bool plainCtrl = event->modifiers() == Qt::ControlModifier;
        if (event->key() == Qt::Key_C && plainCtrl) {
            // Read each time, so that a test can put another item under the cursor.
            QFile file(m_itemFile);
            if (file.open(QIODevice::ReadOnly))
                QApplication::clipboard()->setText(QString::fromUtf8(file.readAll()));
            std::fputs("copy\n", stdout);
        } else if (event->key() != Qt::Key_Control && event->key() != Qt::Key_Alt) {
            std::fputs("other\n", stdout);
        }
        std::fflush(stdout);
    }

private:
    const QString m_itemFile;
};

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    FakeGame game(QString::fromLocal8Bit(argc > 1 ? argv[1] : ""));
    game.showFullScreen();
    return QApplication::exec();
}
