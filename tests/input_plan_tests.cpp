#include "input_plan.hpp"

#include <cassert>
#include <string>

using holdify::verification::parseInputPlan;

int main() {
    {
        const auto plan = parseInputPlan(
            "# platform=ios gd=22091 mod=v0.1.0\r\n"
            "input=0,1\r\n"
            "input=12,0\r\n"
            "input=19,1\r\n"
        );
        assert(plan.ok);
        assert(plan.edges.size() == 3);
        assert(plan.edges[0].tick == 0 && plan.edges[0].pressed);
        assert(plan.edges[1].tick == 12 && !plan.edges[1].pressed);
        assert(plan.edges[2].tick == 19 && plan.edges[2].pressed);
    }

    {
        const std::string plan = "\xEF\xBB\xBF# solver plan\ninput=4,1\n";
        const auto parsed = parseInputPlan(plan);
        assert(parsed.ok);
        assert(parsed.edges.size() == 1);
        assert(parsed.edges[0].tick == 4);
    }

    {
        const auto parsed = parseInputPlan("input=0,2\n");
        assert(!parsed.ok);
        assert(parsed.edges.empty());
    }

    {
        const auto parsed = parseInputPlan("input=5,1\ninput=4,0\n");
        assert(!parsed.ok);
        assert(parsed.edges.empty());
    }

    {
        const auto parsed = parseInputPlan("input=5,1\ninput=5,0\n");
        assert(!parsed.ok);
        assert(parsed.edges.empty());
    }

    {
        const auto parsed = parseInputPlan("input=5,1\ninput=8,1\n");
        assert(!parsed.ok);
        assert(parsed.edges.empty());
    }

    {
        const auto parsed = parseInputPlan("input=5,0\n");
        assert(!parsed.ok);
        assert(parsed.edges.empty());
    }

    {
        const auto parsed = parseInputPlan("attempt=1\ninput=0,1\n");
        assert(!parsed.ok);
        assert(parsed.edges.empty());
    }

    {
        const auto parsed = parseInputPlan("input=0,1,2\n");
        assert(!parsed.ok);
    }

    {
        const auto parsed = parseInputPlan("# only metadata\n");
        assert(!parsed.ok);
    }

    {
        const auto parsed = parseInputPlan("");
        assert(!parsed.ok);
    }

    return 0;
}
