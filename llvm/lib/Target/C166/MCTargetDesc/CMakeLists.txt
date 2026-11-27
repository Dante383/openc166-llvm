add_llvm_component_library(LLVMC166Desc
  C166InstPrinter.cpp
  C166MCAsmInfo.cpp
  C166MCTargetDesc.cpp
  C166TargetStreamer.cpp

  LINK_COMPONENTS
  MC
  Support
  C166Info

  ADD_TO_COMPONENT
  C166
  )
