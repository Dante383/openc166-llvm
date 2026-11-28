//===--- C166.cpp - C166 ToolChain Implementations --------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "C166.h"
#include "clang/Driver/CommonArgs.h"
#include "clang/Driver/Compilation.h"
#include "clang/Driver/Driver.h"
#include "clang/Driver/InputInfo.h"
#include "clang/Options/Options.h"
#include "clang/Driver/DriverDiagnostic.h"
#include "llvm/Option/ArgList.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/Process.h"
#include "llvm/Support/Path.h"

using namespace clang::driver;
using namespace clang::driver::toolchains;
using namespace clang::driver::tools;
using namespace clang;
using namespace llvm::opt;

C166ToolChain::C166ToolChain(const Driver &D, const llvm::Triple &Triple,
                             const ArgList &Args)
    : ToolChain(D, Triple, Args) {
  // openc166 is looked for next to clang first, then on PATH.
  getProgramPaths().push_back(std::string(D.Dir));
}

/// openc166's C runtime: cstart.a66 and lib/*.a66. OPENC166_RUNTIME names
/// it; otherwise it is looked for where openc166 installs it
/// (<prefix>/share/openc166/runtime next to <prefix>/bin/openc166) and in
/// openc166's source tree (runtime/ next to build/cli/openc166).
static std::string findRuntime(StringRef OpenC166) {
  if (std::optional<std::string> Env =
          llvm::sys::Process::GetEnv("OPENC166_RUNTIME"))
    return *Env;
  StringRef Bin = llvm::sys::path::parent_path(OpenC166);
  for (StringRef Rel : {"../share/openc166/runtime", "../../runtime"}) {
    SmallString<256> Dir(Bin);
    llvm::sys::path::append(Dir, Rel);
    llvm::sys::path::remove_dots(Dir, /*remove_dot_dot=*/true);
    SmallString<256> Start(Dir);
    llvm::sys::path::append(Start, "cstart.a66");
    if (llvm::sys::fs::exists(Start))
      return std::string(Dir);
  }
  return "";
}

void C166ToolChain::AddClangSystemIncludeArgs(const ArgList &DriverArgs,
                                              ArgStringList &CC1Args) const {
  if (DriverArgs.hasArg(options::OPT_nostdinc))
    return;
  // Clang's own headers (stdint.h, stddef.h, stdbool.h, limits.h, ...).
  if (!DriverArgs.hasArg(options::OPT_nobuiltininc)) {
    SmallString<128> Dir(getDriver().ResourceDir);
    llvm::sys::path::append(Dir, "include");
    addSystemInclude(DriverArgs, CC1Args, Dir);
  }
  // The C library's (stdio.h, string.h, ...), in openc166's runtime.
  if (DriverArgs.hasArg(options::OPT_nostdlibinc))
    return;
  std::string Runtime = findRuntime(GetProgramPath("openc166"));
  if (!Runtime.empty()) {
    SmallString<256> Dir(Runtime);
    llvm::sys::path::append(Dir, "include");
    addSystemInclude(DriverArgs, CC1Args, Dir);
  }
}

Tool *C166ToolChain::buildLinker() const {
  return new tools::c166::Linker(*this);
}

void c166::Linker::ConstructJob(Compilation &C, const JobAction &JA,
                                const InputInfo &Output,
                                const InputInfoList &Inputs,
                                const ArgList &Args,
                                const char *LinkingOutput) const {
  const Driver &D = getToolChain().getDriver();
  std::string Exec = getToolChain().GetProgramPath(getShortName());
  bool StartFiles =
      !Args.hasArg(options::OPT_nostdlib, options::OPT_nostartfiles);
  bool DefaultLibs =
      !Args.hasArg(options::OPT_nostdlib, options::OPT_nodefaultlibs);

  std::string Runtime;
  if (StartFiles || DefaultLibs) {
    Runtime = findRuntime(Exec);
    if (Runtime.empty())
      D.Diag(diag::err_drv_no_such_file)
          << "openc166 runtime (cstart.a66); set OPENC166_RUNTIME, or link "
             "with -nostdlib";
  }
  // Each memory model has its own runtime (calls, returns and pointers
  // differ): lib/ for small, <model>/lib/ for the others. The startup code
  // is <model>/cstart.a66, or cstart.a66 where the model has none of its
  // own (large: the same as small's).
  SmallString<256> ModelDir(Runtime), Start(Runtime);
  if (const Arg *A = Args.getLastArg(options::OPT_mabi_EQ))
    if (StringRef(A->getValue()) != "small" && !Runtime.empty())
      llvm::sys::path::append(ModelDir, A->getValue());
  {
    SmallString<256> Own(ModelDir);
    llvm::sys::path::append(Own, "cstart.a66");
    llvm::sys::path::append(Start, "cstart.a66");
    if (llvm::sys::fs::exists(Own))
      Start = Own;
  }

  ArgStringList CmdArgs;
  if (StartFiles && !Runtime.empty())
    CmdArgs.push_back(Args.MakeArgString(Start));
  for (const InputInfo &II : Inputs)
    if (II.isFilename())
      CmdArgs.push_back(II.getFilename());
  // -mdpp=24h,28h,25h: what DPP0.. hold, for near data (openc166 --dpp).
  if (const Arg *A = Args.getLastArg(options::OPT_mdpp_EQ)) {
    std::string Dpps;
    for (unsigned I = 0, N = A->getNumValues(); I != N && I != 4; ++I)
      Dpps += (I ? ",DPP" : "DPP") + std::to_string(I) + "=" + A->getValue(I);
    if (A->getNumValues() > 4)
      D.Diag(diag::err_drv_invalid_value) << A->getAsString(Args) << "-mdpp=";
    CmdArgs.push_back("--dpp");
    CmdArgs.push_back(Args.MakeArgString(Dpps));
  }
  // -Wl,... and -Xlinker pass openc166 options (--class, --section, ...).
  Args.AddAllArgValues(CmdArgs, options::OPT_Wl_COMMA, options::OPT_Xlinker);
  if (DefaultLibs && !Runtime.empty()) {
    // Library modules: linked only when the program needs them.
    SmallString<256> Lib(ModelDir);
    llvm::sys::path::append(Lib, "lib");
    CmdArgs.push_back("--lib");
    CmdArgs.push_back(Args.MakeArgString(Lib));
  }
  CmdArgs.push_back("-o");
  CmdArgs.push_back(Output.getFilename());

  C.addCommand(std::make_unique<Command>(JA, *this, ResponseFileSupport::None(),
                                         Args.MakeArgString(Exec), CmdArgs,
                                         Inputs, Output));
}
