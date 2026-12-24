/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file ProfilerProvider.cpp

File Description:
##  Graph of a Profiler base
\**************************************************************/

#include "xnote/graph/ProfilerProvider.hpp"
#include "xnote/graph/Label.hpp"

void xnote::graph::ProfilerProvider::provide(xnote::graph::Model& model) const
{
    model.expect({"person", "org", "place", "account", "phone", "email", "domain", "ip"});
    model.markDone("entities");
    for (const xnote::storage::Record& record: model.records("entities")) {
        xnote::graph::Node node = model.nodeFor(record);
        const std::string type = xnote::graph::Label::text(record.data, "type");

        if (!type.empty()) node.category = type;
        node.label = xnote::graph::Label::quote(xnote::graph::Label::text(record.data, "name"));
        model.add(node);
    }
    for (const xnote::storage::Record& record: model.records("relations")) {
        const std::string from = model.nodeOf("entities", xnote::graph::Label::text(record.data, "from"));
        const std::string to = model.nodeOf("entities", xnote::graph::Label::text(record.data, "to"));

        if (!from.empty() && !to.empty()) model.link(from, to, xnote::graph::Label::text(record.data, "type"), false);
    }
}
