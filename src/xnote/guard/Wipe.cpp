/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 04/12/2026 by @author Tsukini

File Name:
##  @file Wipe.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Verbose
#include <utils/utils.hpp>
#include "xnote/guard/Wipe.hpp"
#include <functional>
#include <exception>
#include <optional>
#include <utility>
#include <cstddef>
#include <string>
#include <mutex>

xnote::guard::Wipe::Wipe(xnote::guard::WipeSteps steps)
: _steps{std::move(steps)}
{
    /* Nothing */
}

bool xnote::guard::Wipe::step_(const std::function<void(void)>& step) noexcept
{
    if (!step) return true;
    try {
        (void)step();
        return true;
    } catch (...) { // the wipe goes on: a failed step must not keep the next ones from running
        return false;
    }
}

bool xnote::guard::Wipe::run(const xnote::guard::Reason reason) noexcept
{
    std::lock_guard lock(this->_run);

    if (this->_done.load()) return false;
    this->_reason = reason;
    this->_done.store(true); // set first: a lock or a trigger seen during the run is already too late
    for (const std::function<void(void)>* step: {&this->_steps.announce, &this->_steps.zero, &this->_steps.revoke, &this->_steps.close})
        if (!this->step_(*step)) ++this->_failures;
    return true;
}

void xnote::guard::Wipe::lock(const std::string& id) noexcept
{
    if (this->_done.load() || !this->_steps.lock) return; // no lock held: a panic during a long save starts at once
    if (!this->step_([this, &id]() {this->_steps.lock(id);})) ++this->_failures;
}

std::optional<xnote::guard::Reason> xnote::guard::Wipe::reason(void) const
{
    std::lock_guard lock(this->_run);

    return this->_reason;
}
