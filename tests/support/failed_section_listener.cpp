#include <catch2/reporters/catch_reporter_event_listener.hpp>
#include <catch2/reporters/catch_reporter_registrars.hpp>

#include <iostream>

class FailedSectionListener : public Catch::EventListenerBase {
  public:
    using Catch::EventListenerBase::EventListenerBase;

    void testCasePartialStarting(Catch::TestCaseInfo const &, uint64_t) override {
        sections.clear();
    }

    void sectionStarting(Catch::SectionInfo const &info) override {
        sections.push_back(info.name);
    }

    // void testCasePartialEnded(Catch::TestCaseStats const &stats, uint64_t partNumber) override {
    //     // if (stats.)
    //     std::cerr << "MYTEST END: " << partNumber << ", " << stats.aborting << std::endl;
    // }

    void assertionEnded(Catch::AssertionStats const &stats) override {
        if (stats.assertionResult.isOk())
            return;

        std::cerr << "\nVISITED SECTIONS OF A FAILED ASSERTION:\n";

        for (const auto &section : sections) {
            std::cerr << " - " << section << '\n';
        }
    }

  private:
    std::vector<std::string> sections;
};

CATCH_REGISTER_LISTENER(FailedSectionListener)
