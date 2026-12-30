import ghidra.app.script.GhidraScript;
import ghidra.app.util.exporter.CppExporter;
import java.io.File;

public class ExportC extends GhidraScript {
    @Override
    public void run() throws Exception {
        String out = getScriptArgs()[0];
        CppExporter ex = new CppExporter();
        boolean ok = ex.export(new File(out), currentProgram, null, monitor);
        println("export ok=" + ok + " -> " + out);
    }
}
