import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.app.cmd.function.DecompilerParameterIdCmd;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.SourceType;
import java.io.*;

/* Like ExportDecomp, but first runs the decompiler's parameter identification on every function and commits the signatures to the program, so that call sites
   and definitions agree on the arguments (native recompilation needs that).  Args: output file. */
public class ExportDecompPid extends GhidraScript {
    @Override
    public void run() throws Exception {
        String out = getScriptArgs().length > 0 ? getScriptArgs()[0] : "decomp_pid.c";
        DecompilerParameterIdCmd cmd = new DecompilerParameterIdCmd("ParamID", currentProgram.getMemory().getLoadedAndInitializedAddressSet(), SourceType.ANALYSIS, false, false, 60);
        cmd.applyTo(currentProgram, monitor);
        println("param id done: " + cmd.getStatusMsg());
        DecompInterface di = new DecompInterface();
        di.openProgram(currentProgram);
        try (PrintWriter w = new PrintWriter(new FileWriter(out))) {
            FunctionIterator it = currentProgram.getFunctionManager().getFunctions(true);
            int n = 0;
            while (it.hasNext() && !monitor.isCancelled()) {
                Function f = it.next();
                DecompileResults r = di.decompileFunction(f, 30, monitor);
                w.println("// ==== " + f.getName() + " @ " + f.getEntryPoint());
                if (r.decompileCompleted()) w.println(r.getDecompiledFunction().getC());
                else w.println("// decompile failed");
                n++;
            }
            println("decompiled " + n);
        }
    }
}
