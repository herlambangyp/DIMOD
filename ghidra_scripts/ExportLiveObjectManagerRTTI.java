// ExportLiveObjectManagerRTTI.java
// Run this script in Ghidra with gamedll_x64_rwdi.dll open.
// It resolves runtime-observed RTTI addresses (converted to RVAs) against
// the program image base and exports symbols, data, bytes, and xrefs.

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Data;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;
import ghidra.program.model.symbol.Symbol;
import ghidra.program.model.symbol.SymbolIterator;
import java.io.File;
import java.io.PrintWriter;
import java.util.ArrayList;
import java.util.List;

public class ExportLiveObjectManagerRTTI extends GhidraScript {

    private static final long[] RTTI_RVAS = {
        0x12BEA70L, 0x12BF680L, 0x1281480L, 0x127E6B0L,
        0x12B8580L, 0x12B8320L, 0x1307490L, 0x12C5B80L,
        0x12EA220L, 0x12F4DB0L, 0x1304B80L, 0x12EB170L,
        0x12C3350L, 0x12C3160L, 0x127DCD0L, 0x12A8190L,
        0x128B810L, 0x12BC640L, 0x12DFE50L, 0x12F4FA0L,
        0x12BD200L, 0x127D5D0L
    };

    private static String hex(long value) {
        return String.format("0x%016X", value);
    }

    private void appendAddressReport(StringBuilder out, Address address) {
        out.append("\n============================================================\n");
        out.append("ADDRESS ").append(address).append("\n");
        out.append("OFFSET ").append(hex(address.getOffset())).append("\n");

        Data data = currentProgram.getListing().getDataContaining(address);
        if (data != null) {
            out.append("DATA ").append(data.getDataType().getName())
               .append(" length=").append(data.getLength())
               .append(" value=").append(data.getValue()).append("\n");
            out.append("DATA-MNEMONIC ").append(data).append("\n");
        } else {
            out.append("DATA <undefined at address>\n");
        }

        Function function =
            currentProgram.getFunctionManager().getFunctionContaining(address);
        out.append("FUNCTION ")
           .append(function == null ? "<none>" :
               function.getName() + " @ " + function.getEntryPoint())
           .append("\n");

        SymbolIterator symbols = currentProgram.getSymbolTable().getSymbols(address);
        int symbolCount = 0;
        while (symbols.hasNext() && symbolCount < 32) {
            Symbol symbol = symbols.next();
            out.append("SYMBOL ").append(symbol.getName())
               .append(" type=").append(symbol.getSymbolType())
               .append(" source=").append(symbol.getSource())
               .append("\n");
            symbolCount++;
        }
        if (symbolCount == 0) out.append("SYMBOL <none>\n");

        ReferenceIterator refs =
            currentProgram.getReferenceManager().getReferencesTo(address);
        int refCount = 0;
        while (refs.hasNext() && refCount < 100) {
            Reference ref = refs.next();
            out.append("XREF ").append(ref.getFromAddress())
               .append(" type=").append(ref.getReferenceType())
               .append(" operand=").append(ref.getOperandIndex())
               .append("\n");
            refCount++;
        }
        out.append("XREF-COUNT-SHOWN ").append(refCount).append("\n");

        if (currentProgram.getMemory().contains(address)) {
            out.append("BYTES ");
            int length = 0x60;
            for (int i = 0; i < length; i++) {
                Address at = address.add(i);
                if (!currentProgram.getMemory().contains(at)) break;
                try {
                    out.append(String.format("%02X ",
                        currentProgram.getMemory().getByte(at) & 0xff));
                } catch (Exception e) {
                    out.append("?? ");
                }
            }
            out.append("\n");

            for (int i = 0; i < 0x60; i += 8) {
                Address at = address.add(i);
                if (!currentProgram.getMemory().contains(at)) break;
                try {
                    long qword = currentProgram.getMemory().getLong(at);
                    out.append("QWORD ").append(at).append(" = ")
                       .append(hex(qword)).append("\n");
                } catch (Exception e) {
                    out.append("QWORD ").append(at).append(" = <read error>\n");
                }
            }
        }
    }

    @Override
    public void run() throws Exception {
        Address imageBase = currentProgram.getImageBase();
        StringBuilder report = new StringBuilder();
        report.append("LIVE OBJECT MANAGER RTTI RESOLUTION\n");
        report.append("Program: ").append(currentProgram.getName()).append("\n");
        report.append("Image base: ").append(imageBase).append("\n");
        report.append("Runtime module base inferred from SpawnPoint: ")
              .append("runtime SpawnPoint 0x7FF89E4C03C0 - RVA 0x12803C0 ")
              .append("= 0x7FF89D240000\n");
        report.append("The runtime addresses are converted to RVAs; ")
              .append("the current Ghidra image base is then added.\n");

        for (long rva : RTTI_RVAS) {
            Address address = imageBase.add(rva);
            println("Inspecting RTTI candidate RVA " + hex(rva) + " -> " + address);
            appendAddressReport(report, address);
        }

        File desktop = new File(System.getProperty("user.home"), "Desktop");
        if (!desktop.exists()) desktop = new File(System.getProperty("user.home"));
        File output = new File(desktop, "DIMOD_LIVE_RTTI_REPORT.txt");
        try (PrintWriter writer = new PrintWriter(output, "UTF-8")) {
            writer.print(report.toString());
        }

        println("==================================================");
        println("RTTI report saved: " + output.getAbsolutePath());
        println("Inspected candidates: " + RTTI_RVAS.length);
    }
}
