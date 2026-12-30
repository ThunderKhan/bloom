#include "recover.h"
#include <cassert>
#include <iostream>
using namespace bloom::recover;

int main(int argc, char** argv) {
    winrt::init_apartment();
    winrt::check_hresult(MFStartup(MF_VERSION));
    auto editDouble = [](const Project&, const string& s) {
        return Parser(s).read()["revision"].integer() == 3;
    };
    int expected = std::stoi(argv[1]);
    try {
        Session session(std::filesystem::current_path()/"test.bloom",editDouble);
        std::cout << "duration " << session.durationUs() << " reason " << int(session.reason()) << std::endl;
        assert(session.durationUs() == expected*1000000LL);
        if (expected == 10) {
            assert(session.offersBackup());
            auto dest = session.confirm(true);
            Session recovered(dest,editDouble);
            assert(recovered.project().id != session.project().id);
            assert(recovered.durationUs() == session.durationUs() && recovered.reason() == Reason::Complete);
            assert(!recovered.offersBackup() && !recovered.revisionBytes().empty());
        } else if (!expected) {
            try { session.confirm(); assert(false); }
            catch (Reason r) { assert(r == Reason::NoPrefix); }
        }
    } catch (Reason r) {
        std::cout << "rejected " << int(r) << std::endl;
        assert(expected == -int(r));
    }
    MFShutdown();
}
