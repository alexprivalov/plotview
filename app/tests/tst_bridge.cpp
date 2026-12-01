#include <QTest>

#include <string>
#include <string_view>

#include "plotview/plotview.h"
#include "plotview/sink.h"

namespace {

std::span<const uint8_t> bytes(std::string_view s)
{
    return { reinterpret_cast<const uint8_t*>(s.data()), s.size() };
}

rust::Box<pv::Job> parseOk(std::string_view hpgl)
{
    auto job = pv::parse(bytes(hpgl));
    if (!job) {
        qFatal("%s", std::string(job.error().message).c_str());
    }
    return std::move(*job);
}

constexpr std::string_view twoShapes = "IN;SP1;PU400,400;PD2400,400,1400,2132,400,400;"
                                       "PU3000,400;PD5000,400,5000,2400,3000,2400,3000,400;PU0,0;";

} // namespace

class TestBridge : public QObject {
    Q_OBJECT

private slots:
    void parsesGeometry()
    {
        auto job = parseOk(twoShapes);
        QCOMPARE(job->cut_count(), size_t(2));
        QCOMPARE(job->cut(0).size(), size_t(4));
        QCOMPARE(job->cut(0)[1].x, 60.0);
        QCOMPARE(job->cut(99).size(), size_t(0));
        QCOMPARE(job->travel().size(), size_t(6));
        const pv::Rect box = job->bbox();
        QCOMPARE(box.min.x, 10.0);
        QCOMPARE(box.max.y, 60.0);
    }

    void reportsErrorWithOffset()
    {
        auto job = pv::parse(bytes("IN;PU0,0;PD4000,0,4000;ZZ12;"));
        QVERIFY(!job);
        QCOMPARE(job.error().kind, pv::ErrorKind::OddCoordinates);
        QCOMPARE(job.error().offset, size_t(9));
        QVERIFY(std::string(job.error().message).ends_with("at byte 9"));
    }

    void sendsToSink()
    {
        auto job = parseOk(twoShapes);
        std::string out;
        size_t lastSent = 0, lastTotal = 1;
        pv::Sink sink;
        sink.onWrite = [&](rust::Slice<const uint8_t> c) { out.append(c.begin(), c.end()); };
        sink.onProgress = [&](size_t sent, size_t total) { lastSent = sent, lastTotal = total; };
        QVERIFY(job->send(sink, 0));
        QCOMPARE(out.size(), lastTotal);
        QCOMPARE(lastSent, lastTotal);
        QVERIFY(pv::parse(bytes(out)).has_value());
    }

    void cancelLiftsKnife()
    {
        auto job = parseOk(twoShapes);
        std::string out;
        pv::Sink sink;
        sink.onWrite = [&](rust::Slice<const uint8_t> c) { out.append(c.begin(), c.end()); };
        sink.cancel = true;
        QVERIFY(!job->send(sink, 0));
        QCOMPARE(out, std::string("PU;"));
    }

    void sinkExceptionBecomesError()
    {
        auto job = parseOk(twoShapes);
        pv::Sink sink;
        sink.onWrite = [](rust::Slice<const uint8_t>) { throw std::runtime_error("disk full"); };
        try {
            job->send(sink, 0);
            QFAIL("expected rust::Error");
        } catch (const rust::Error& e) {
            QCOMPARE(std::string(e.what()), std::string("disk full"));
        }
    }
};

QTEST_APPLESS_MAIN(TestBridge)
#include "tst_bridge.moc"
