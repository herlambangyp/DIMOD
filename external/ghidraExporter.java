
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;

import java.io.BufferedWriter;
import java.io.File;
import java.io.FileWriter;
import java.io.IOException;

public class ExportAllDecompiledFunctions extends ghidra.app.script.GhidraScript {

    private static final String OUTPUT_DIR = "C:\\Ghidra_byHYP_Export";
    private static final int FUNCTIONS_PER_FILE = 100;
    private static final int DECOMPILE_TIMEOUT = 60;

    @Override
    public void run() throws Exception {
        String programName = currentProgram.getName();
        int extensionIndex = programName.lastIndexOf('.');

        if (extensionIndex > 0) {
            programName = programName.substring(0, extensionIndex);
        }

        programName = programName.replaceAll("[\\\\/:*?\"<>|]", "_");

        programName = programName.replaceAll("[. ]+$", "");

        File outputFolder = new File(OUTPUT_DIR, programName);

        if (!outputFolder.exists() && !outputFolder.mkdirs()) {
            println("ERROR: Tidak bisa membuat folder output.");
            return;
        }

        DecompInterface decompiler = new DecompInterface();

        if (!decompiler.openProgram(currentProgram)) {
            println("ERROR: Gagal membuka program untuk dekompilasi.");
            decompiler.dispose();
            return;
        }

        BufferedWriter indexWriter = null;
        BufferedWriter partWriter = null;

        int functionNumber = 0;
        int partNumber = 0;
        int successCount = 0;
        int failedCount = 0;

        int totalFunctions =
            currentProgram.getFunctionManager().getFunctionCount();

        monitor.initialize(totalFunctions);

        try {

            indexWriter = new BufferedWriter(
                new FileWriter(new File(outputFolder, "index.txt"))
            );

            indexWriter.write("DECOMPILED FUNCTION INDEX");
            indexWriter.newLine();
            indexWriter.write("Program: " + currentProgram.getName());
            indexWriter.newLine();
            indexWriter.write("Total functions: " + totalFunctions);
            indexWriter.newLine();
            indexWriter.newLine();

            FunctionIterator functions =
                currentProgram.getFunctionManager().getFunctions(true);

            while (functions.hasNext() && !monitor.isCancelled()) {

                Function function = functions.next();

                // Buat file baru setiap 100 fungsi.
                if (functionNumber % FUNCTIONS_PER_FILE == 0) {

                    if (partWriter != null) {
                        partWriter.close();
                    }

                    partNumber++;

                    String fileName = String.format(
                        "part_%04d.txt", partNumber
                    );

                    partWriter = new BufferedWriter(
                        new FileWriter(new File(outputFolder, fileName))
                    );

                    println("Membuat " + fileName);
                }

                functionNumber++;

                String functionName = function.getName();
                String address = function.getEntryPoint().toString();

                monitor.setProgress(functionNumber);
                monitor.setMessage(
                    "Decompiling " + functionNumber + "/" +
                    totalFunctions + ": " + functionName
                );

                partWriter.newLine();
                partWriter.write("==================================================");
                partWriter.newLine();
                partWriter.write("FUNCTION: " + functionName);
                partWriter.newLine();
                partWriter.write("ADDRESS: " + address);
                partWriter.newLine();
                partWriter.write("==================================================");
                partWriter.newLine();
                partWriter.newLine();

                String status = "FAILED";
                String errorMessage = "";

                try {

                    DecompileResults result = decompiler.decompileFunction(
                        function,
                        DECOMPILE_TIMEOUT,
                        monitor
                    );

                    if (result != null &&
                        result.decompileCompleted() &&
                        result.getDecompiledFunction() != null) {

                        String pseudocode =
                            result.getDecompiledFunction().getC();

                        partWriter.write(pseudocode);

                        status = "OK";
                        successCount++;

                    } else {

                        errorMessage = result == null
                            ? "No decompile result"
                            : result.getErrorMessage();

                        partWriter.write(
                            "DECOMPILATION FAILED: " + errorMessage
                        );

                        failedCount++;
                    }

                } catch (Exception e) {

                    errorMessage = e.toString();

                    partWriter.write(
                        "EXCEPTION: " + errorMessage
                    );

                    failedCount++;
                }

                partWriter.newLine();
                partWriter.newLine();

                indexWriter.write(
                    address + "\t" +
                    functionName + "\t" +
                    status + "\t" +
                    errorMessage.replace('\n', ' ').replace('\t', ' ')
                );

                indexWriter.newLine();

                if (functionNumber % 25 == 0) {
                    println(
                        "Progress: " + functionNumber + "/" +
                        totalFunctions +
                        " | Success: " + successCount +
                        " | Failed: " + failedCount
                    );
                }
            }

            indexWriter.newLine();
            indexWriter.write("EXPORT SUMMARY");
            indexWriter.newLine();
            indexWriter.write("Processed: " + functionNumber);
            indexWriter.newLine();
            indexWriter.write("Success: " + successCount);
            indexWriter.newLine();
            indexWriter.write("Failed: " + failedCount);
            indexWriter.newLine();

        } finally {

            if (partWriter != null) {
                partWriter.close();
            }

            if (indexWriter != null) {
                indexWriter.close();
            }

            decompiler.dispose();
        }

        println("");
        println("======================================");
        println("EXPORT SELESAI");
        println("Total diproses: " + functionNumber);
        println("Berhasil: " + successCount);
        println("Gagal: " + failedCount);
        println("Folder: " + outputFolder.getAbsolutePath());
        println("======================================");
    }
}
