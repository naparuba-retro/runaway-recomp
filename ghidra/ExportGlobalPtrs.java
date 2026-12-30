import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.app.cmd.function.DecompilerParameterIdCmd;
import ghidra.program.model.listing.*;
import ghidra.program.model.listing.Function.FunctionUpdateType;
import ghidra.program.model.data.*;
import ghidra.program.model.symbol.SourceType;
import java.io.*;
import java.util.*;
import ghidra.program.model.pcode.*;

/* ExportDecompPid plus hand-set signatures for functions whose stack arguments (rectangles passed by value) the parameter identification cannot see.
   The signatures are read from ghidra/sigs.txt: lines "ADDRESS NUMBER_OF_INT_PARAMETERS".  Args: output file. */
public class ExportGlobalPtrs extends GhidraScript {
    @Override
    public void run() throws Exception {
        String out = getScriptArgs().length > 0 ? getScriptArgs()[0] : "global_ptrs.txt";
        DecompilerParameterIdCmd cmd = new DecompilerParameterIdCmd("ParamID", currentProgram.getMemory().getLoadedAndInitializedAddressSet(), SourceType.ANALYSIS, false, false, 60);
        cmd.applyTo(currentProgram, monitor);
        int tx = currentProgram.startTransaction("sigs");
        try (BufferedReader r = new BufferedReader(new FileReader(new java.io.File(getSourceFile().getParentFile().getAbsolutePath(), "sigs.txt")))) {
            String l;
            while ((l = r.readLine()) != null) {
                l = l.trim(); if (l.isEmpty() || l.startsWith("#")) continue;
                String[] p = l.split("\s+");
                Function f = getFunctionAt(toAddr(p[0]));
                if (f == null) { println("no function at " + p[0]); continue; }
                int n = Integer.parseInt(p[1]); List<Parameter> ps = new ArrayList<>();
                for (int i = 0; i < n; i++) ps.add(new ParameterImpl("p" + (i + 1), IntegerDataType.dataType, currentProgram));
                f.setCallingConvention("__cdecl");
                f.replaceParameters(ps, FunctionUpdateType.DYNAMIC_STORAGE_ALL_PARAMS, true, SourceType.USER_DEFINED);
                println("set " + p[0] + " to " + n + " int parameters");
            }
        }
        try (BufferedReader r2 = new BufferedReader(new FileReader(new java.io.File(getSourceFile().getParentFile().getAbsolutePath(), "retint.txt")))) {
            String l;
            while ((l = r2.readLine()) != null) {
                l = l.trim(); if (l.isEmpty() || l.startsWith("#")) continue;
                Function f = getFunctionAt(toAddr(l));
                if (f == null) { println("no function at " + l); continue; }
                f.setReturnType(IntegerDataType.dataType, SourceType.USER_DEFINED);
            }
        }
        currentProgram.endTransaction(tx, true);
        DecompInterface di = new DecompInterface();
        di.openProgram(currentProgram);
        try (PrintWriter w = new PrintWriter(new FileWriter(out))) {
            FunctionIterator it = currentProgram.getFunctionManager().getFunctions(true);
            int n = 0;
            while (it.hasNext() && !monitor.isCancelled()) {
                Function f = it.next();
                DecompileResults r = di.decompileFunction(f, 30, monitor);
                if (r.decompileCompleted() && r.getHighFunction() != null) {
                    Iterator<HighSymbol> si = r.getHighFunction().getGlobalSymbolMap().getSymbols();
                    while (si.hasNext()) {
                        HighSymbol hs = si.next(); DataType dt = hs.getDataType();
                        if (dt instanceof Pointer) w.println("G " + f.getEntryPoint() + " " + hs.getName() + " " + dt.getName());
                    }
                }
                n++;
            }
            println("decompiled " + n);
        }
    }
}
