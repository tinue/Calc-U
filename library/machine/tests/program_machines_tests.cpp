#include "TestHarness.hpp"
#include "machine/ProgramMachines.hpp"

// The machines an assembled program names, against the running model.

using namespace calcu::machine;

TEST(machine_names_are_models) {
    CHECK_EQ(modelOfMachineName("pc1500a"), std::string("PC-1500A"));
    CHECK_EQ(modelOfMachineName("pc1403h"), std::string("PC-1403H"));
    CHECK_EQ(modelOfMachineName("pc1600"), std::string("PC-1600"));
}

TEST(a_program_names_the_machines_it_is_for) {
    const auto on = [](const char* model, const char* regionalOf = "") {
        MachineDescriptor d;
        d.model = ModelId{model};
        d.regionalOf = ModelId{regionalOf};
        return d;
    };
    CHECK_EQ(wrongMachine("memtest.asm", {"pc1500a"}, on("PC-1500")),
             std::string("memtest.asm is for the PC-1500A; this is a PC-1500."));
    CHECK_EQ(wrongMachine("p.asm", {"pc1401", "pc1402"}, on("PC-1403")),
             std::string("p.asm is for the PC-1401 and PC-1402; this is a PC-1403."));
    CHECK(wrongMachine("p.asm", {"pc1500", "pc1500a"}, on("PC-1500A")).empty());
    CHECK(wrongMachine("p.asm", {}, on("PC-1403H")).empty());   // names none: says nothing
    CHECK(wrongMachine("p.asm", {"pc1350"}, on("PC-1350J", "PC-1350")).empty());
    CHECK_EQ(wrongMachine("p.asm", {"pc1360"}, on("PC-1350J", "PC-1350")),
             std::string("p.asm is for the PC-1360; this is a PC-1350J."));
}
