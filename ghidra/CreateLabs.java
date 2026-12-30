import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.program.model.address.*;
import ghidra.program.model.listing.*;
import java.io.*;
import java.nio.file.*;
import java.util.*;

public class CreateLabs extends GhidraScript {
    @Override
    public void run() throws Exception {
        String list = getScriptArgs()[0], out = getScriptArgs()[1];
        List<String> addrs = Files.readAllLines(Paths.get(list));
        int created = 0, existing = 0, failed = 0;
        List<Function> fns = new ArrayList<>();
        for (String a : addrs) {
            if (a.trim().isEmpty()) continue;
            Address ad = toAddr("0x" + a.trim());
            Function f = getFunctionAt(ad);
            if (f != null) { existing++; fns.add(f); continue; }
            disassemble(ad);
            f = createFunction(ad, null);
            if (f != null) { created++; fns.add(f); } else failed++;
        }
        println("created " + created + " existing " + existing + " failed " + failed);
        DecompInterface di = new DecompInterface();
        di.openProgram(currentProgram);
        try (PrintWriter w = new PrintWriter(new FileWriter(out))) {
            for (Function f : fns) {
                if (monitor.isCancelled()) break;
                DecompileResults r = di.decompileFunction(f, 30, monitor);
                w.println("// ==== " + f.getName() + " @ " + f.getEntryPoint());
                if (r.decompileCompleted()) w.println(r.getDecompiledFunction().getC()); else w.println("// decompile failed");
            }
        }
        println("decompiled " + fns.size());
    }
}
