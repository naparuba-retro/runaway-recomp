import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.data.*;
import ghidra.program.model.lang.Register;
import ghidra.program.model.listing.Function.FunctionUpdateType;
import ghidra.app.cmd.function.DecompilerParameterIdCmd;
import ghidra.program.model.symbol.SourceType;
import java.io.*;
import java.util.*;

/* Re-decompiles some functions after giving the C runtime's __ftol() the value it really takes: ST0 (the x87 register the compiler left it in).  Without that the
   decompiler drops the whole floating point computation that feeds each __ftol().  Args: output file, then function names. */
public class ExportDecompX87 extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] a = getScriptArgs();
        String out = a[0];
        List<Function> fts = new ArrayList<>();
        for (Function f : currentProgram.getListing().getGlobalFunctions("__ftol")) fts.add(f);
        println("__ftol functions: " + fts.size());
        Register st0 = currentProgram.getRegister("ST0");
        println("ST0 register: " + st0);
        DataType dt = null;
        try { dt = (DataType) Class.forName("ghidra.program.model.data.Float10DataType").getField("dataType").get(null); } catch (Throwable t) { println("no Float10DataType: " + t); }
        if (dt == null) dt = DoubleDataType.dataType;
        if (System.getenv("X87_NOFTOL") != null) fts.clear();      // reproduce the older text (without the ST0 parameter)
        if (System.getenv("X87_INLINE") != null) {      // alternative: let the decompiler see __ftol's own instructions (fistp pops ST0)
            for (Function f : fts) { int tx = currentProgram.startTransaction("inl"); try { f.setInline(true); println("inline " + f.getName()); } finally { currentProgram.endTransaction(tx, true); } }
            fts.clear();
        }
        for (Function f : fts) {
            int tx = currentProgram.startTransaction("ftol");
            try {
                Parameter p = new ParameterImpl("st0", dt, st0, currentProgram);
                f.updateFunction(null, null, Arrays.asList((Variable) p), FunctionUpdateType.CUSTOM_STORAGE, true, SourceType.USER_DEFINED);
                println("updated " + f.getName() + " @ " + f.getEntryPoint() + " : " + f.getSignature().getPrototypeString());
            } finally { currentProgram.endTransaction(tx, true); }
        }
        DecompilerParameterIdCmd cmd = new DecompilerParameterIdCmd("ParamID", currentProgram.getMemory().getLoadedAndInitializedAddressSet(), SourceType.ANALYSIS, false, false, 60);
        cmd.applyTo(currentProgram, monitor);
        println("param id done: " + cmd.getStatusMsg());
        DecompInterface di = new DecompInterface();
        di.openProgram(currentProgram);
        try (PrintWriter w = new PrintWriter(new FileWriter(out))) {
            for (int i = 1; i < a.length; i++) {
                for (Function f : currentProgram.getListing().getGlobalFunctions(a[i])) {
                    DecompileResults r = di.decompileFunction(f, 60, monitor);
                    w.println("// ==== " + f.getName() + " @ " + f.getEntryPoint());
                    if (r.decompileCompleted()) w.println(r.getDecompiledFunction().getC()); else w.println("// decompile failed");
                }
            }
        }
    }
}
