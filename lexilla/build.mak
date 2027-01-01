# Part of Papyre, not of Lexilla: builds the lexers that Papyre uses, for nmake
CXXFLAGS=-nologo -TP -MP -W3 -EHsc -std:c++20 -utf-8 -O2 -MT -DNDEBUG -D_CRT_SECURE_NO_WARNINGS -GL -Iinclude -Ilexlib -I..\scintilla\include

OBJS=\
	bin\LexAda.obj \
	bin\LexAsciidoc.obj \
	bin\LexAsm.obj \
	bin\LexBash.obj \
	bin\LexBatch.obj \
	bin\LexBibTeX.obj \
	bin\LexCPP.obj \
	bin\LexCSS.obj \
	bin\LexCaml.obj \
	bin\LexCmake.obj \
	bin\LexCoffeeScript.obj \
	bin\LexD.obj \
	bin\LexDart.obj \
	bin\LexDiff.obj \
	bin\LexErlang.obj \
	bin\LexFSharp.obj \
	bin\LexFortran.obj \
	bin\LexHTML.obj \
	bin\LexHaskell.obj \
	bin\LexJSON.obj \
	bin\LexJulia.obj \
	bin\LexLaTeX.obj \
	bin\LexLisp.obj \
	bin\LexLua.obj \
	bin\LexMake.obj \
	bin\LexNim.obj \
	bin\LexPascal.obj \
	bin\LexPerl.obj \
	bin\LexPowerShell.obj \
	bin\LexProps.obj \
	bin\LexPython.obj \
	bin\LexR.obj \
	bin\LexRegistry.obj \
	bin\LexRuby.obj \
	bin\LexRust.obj \
	bin\LexSQL.obj \
	bin\LexTCL.obj \
	bin\LexTOML.obj \
	bin\LexVB.obj \
	bin\LexVHDL.obj \
	bin\LexVerilog.obj \
	bin\LexYAML.obj \
	bin\LexZig.obj \
	bin\Accessor.obj \
	bin\CharacterCategory.obj \
	bin\CharacterSet.obj \
	bin\DefaultLexer.obj \
	bin\InList.obj \
	bin\LexAccessor.obj \
	bin\LexerBase.obj \
	bin\LexerModule.obj \
	bin\LexerSimple.obj \
	bin\OptionSet.obj \
	bin\PropSetSimple.obj \
	bin\StyleContext.obj \
	bin\WordList.obj

bin\lexilla.lib: $(OBJS)
	lib -nologo -LTCG -OUT:$@ $(OBJS)

{lexers}.cxx{bin}.obj::
	$(CXX) $(CXXFLAGS) -c -Fobin\ $<

{lexlib}.cxx{bin}.obj::
	$(CXX) $(CXXFLAGS) -c -Fobin\ $<
