# Copyright (C) 2025 Bayerische Motoren Werke Aktiengesellschaft (BMW AG)
# SPDX-License-Identifier: Apache-2.0
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

from abc import abstractmethod
import datetime
import logging
import os
import struct
import sys

from fuzz_module_manager import FuzzModuleManager, ImportFunction, ValueType


class ConsoleHandler(logging.StreamHandler):
    def emit(self, record):
        msg = self.format(record)
        print(msg)


class DbgFuzz:
    _exitOnFirstError = False

    __recordTypes = {
        ImportFunction.LogI32.value: (ValueType.I32,),
        ImportFunction.LogI64.value: (ValueType.I64,),
        ImportFunction.LogF32.value: (ValueType.F32,),
        ImportFunction.LogF64.value: (ValueType.F64,),
        ImportFunction.CallExport.value: (ValueType.I32, ValueType.I32),
        ImportFunction.Sleep.value: (ValueType.I32, ValueType.I32),
        ImportFunction.CallExportCatch.value: (ValueType.I32,),
        ImportFunction.ExportCall.value: (ValueType.I32,),
        ImportFunction.StartTrap.value: (),
        ImportFunction.ExportTrap.value: (ValueType.I32,),
    }

    def __init__(
        self,
        targetDir: str,
        execPrefix: str,
        nativeBuildFolder: str,
        fuzzOffset: str,
        compileNatively: bool,
    ) -> None:
        self.count = 0
        self.oldFunctionsExecuted = 0

        self.timeBinaries = 0
        self.timeReference = 0
        self.__compileNatively = compileNatively
        self.__fuzzModuleManager = FuzzModuleManager(
            targetDir, execPrefix, nativeBuildFolder, fuzzOffset
        )
        self.__failedExecutions = 0

        logLevel = os.getenv("VB_FUZZ_LOGGING_LEVEL", "")

        if logLevel.lower() == "debug":
            logging.basicConfig(level=logging.DEBUG)

        self.__logger = logging.getLogger()
        handler = ConsoleHandler(stream=sys.stdout)
        self.__logger.addHandler(handler)

    def processBreakPoint(self) -> bool:
        if self.count == 0:
            self.startTime = datetime.datetime.now()
            self.oldTime = datetime.datetime.now()
        else:
            if self.__checkLastError() and self._exitOnFirstError:
                return True
            if self.count % 300 == 0:
                functionsExecuted = self.getIntByVariableName("functionsExecuted")

                newTime = datetime.datetime.now()
                totalTime = (newTime - self.startTime).total_seconds()
                output = (
                    f"{functionsExecuted} function calls ({self.count} modules) executed in {round((newTime - self.startTime).total_seconds(), 1)} s ({self.__failedExecutions} failed) - {round((functionsExecuted - self.oldFunctionsExecuted)/((newTime - self.oldTime).total_seconds()), 1)} f/s (last 300 modules), {round(functionsExecuted/((newTime - self.startTime).total_seconds()), 1)} f/s (all)\n"
                    f"{round(100 * self.timeBinaries/totalTime, 1)}% of time spent generating binaries, {round(100 * self.timeReference/totalTime, 1)}% for executing reference interpreter, {round(100 * (1 - (self.timeBinaries + self.timeReference)/totalTime), 1)}% for VB execution\n"
                )
                self.oldFunctionsExecuted = functionsExecuted
                self.oldTime = newTime

                self.__fuzzModuleManager.writeStatus(output)

        self.setVariableBool("VBHELPER_GDB_FUZZ_ITERATION_FAILED", False)

        buf_adr = self.getAddressByVariableName("VBHELPER_GDB_FUZZ_INPUT_BINARY")
        cur_buf_len = self.getIntByVariableName(
            "VBHELPER_GDB_FUZZ_INPUT_BINARY_ACTUAL_LENGTH"
        )

        self.time1 = datetime.datetime.now()

        self.__fuzzModuleManager.generateWasmBinary()

        new_binary = ""
        if self.__compileNatively:
            self.setVariableBool("VBHELPER_INPUT_IS_ALREADY_COMPILED", True)
            new_binary = self.__fuzzModuleManager.generateAndLoadNativeBinary()
        else:
            self.setVariableBool("VBHELPER_INPUT_IS_ALREADY_COMPILED", False)
            new_binary = self.__fuzzModuleManager.loadWasmBinary()

        self.time2 = datetime.datetime.now()
        reference_plan = self.__fuzzModuleManager.generateReferenceOutput()
        self.time3 = datetime.datetime.now()

        self.timeBinaries = (
            self.timeBinaries + (self.time2 - self.time1).total_seconds()
        )
        self.timeReference = (
            self.timeReference + (self.time3 - self.time2).total_seconds()
        )

        self.setMemoryByAddress(buf_adr, reference_plan)
        self.setMemoryByAddress(buf_adr + len(reference_plan), new_binary)
        self.setVariableInt("VBHELPER_GDB_FUZZ_INPUT_PLAN_LENGTH", len(reference_plan))
        self.setVariableInt(
            "VBHELPER_GDB_FUZZ_INPUT_BINARY_ACTUAL_LENGTH",
            len(reference_plan) + len(new_binary),
        )

        self.count = self.count + 1
        return False

    def __checkLastError(self) -> bool:
        if self.getIntByVariableName("VBHELPER_GDB_FUZZ_ITERATION_SKIPPED"):
            self.__logger.debug(
                "Iteration skipped due to resource or implementation limits"
            )
            return False
        last_iteration_failed = self.getIntByVariableName(
            "VBHELPER_GDB_FUZZ_ITERATION_FAILED"
        )

        lastExecutionWithError = last_iteration_failed != 0
        errorMessageList = []
        if not lastExecutionWithError:
            referenceValues = self.__fuzzModuleManager.getRefValues()
            self.__logger.debug("reference values are:")
            self.__logger.debug(referenceValues)

            outputResultBytesLength = self.getIntByVariableName(
                "VBHELPER_GDB_FUZZ_OUTPUT_RESULT_LENGTH"
            )
            valueSizes = {
                ValueType.I32: 4,
                ValueType.F32: 4,
                ValueType.I64: 8,
                ValueType.F64: 8,
            }
            expectedResultBytesLength = 8 * len(referenceValues)
            if expectedResultBytesLength != outputResultBytesLength:
                lastExecutionWithError = True
                errorMessageList.append(
                    f"reference result size mismatch: actual {outputResultBytesLength}, "
                    f"expected {expectedResultBytesLength}"
                )

            if not lastExecutionWithError and outputResultBytesLength > 0:
                outputResultBytes = self.getBytesByVariableName(
                    "VBHELPER_GDB_FUZZ_OUTPUT_RESULT", outputResultBytesLength
                )

                self.__logger.debug(outputResultBytes)
                offset = 0
                for valueType, expectedBits in referenceValues:
                    valueSize = valueSizes[valueType]
                    actualBits = int.from_bytes(
                        outputResultBytes[offset : offset + valueSize], "little"
                    )
                    offset += 8
                    if valueType == ValueType.F32:
                        matches = actualBits == expectedBits or (
                            self.__isF32NanBits(actualBits)
                            and self.__isF32NanBits(expectedBits)
                        )
                    elif valueType == ValueType.F64:
                        matches = actualBits == expectedBits or (
                            self.__isF64NanBits(actualBits)
                            and self.__isF64NanBits(expectedBits)
                        )
                    else:
                        matches = actualBits == expectedBits
                    if not matches:
                        lastExecutionWithError = True
                        errorMessageList.append(
                            f"wrong {valueType.name.lower()} result: bits actual "
                            f"0x{actualBits:0{valueSize * 2}x} vs. expected "
                            f"0x{expectedBits:0{valueSize * 2}x}"
                        )

            if not lastExecutionWithError:
                traceLength = self.getIntByVariableName(
                    "VBHELPER_GDB_FUZZ_OUTPUT_TRACE_LENGTH"
                )
                trace = self.getBytesByVariableName(
                    "VBHELPER_GDB_FUZZ_OUTPUT_MESSAGE", traceLength
                )
                traceErrors = self.__compareTrace(
                    trace, self.__fuzzModuleManager.getReferenceOutput()
                )
                if traceErrors:
                    lastExecutionWithError = True
                    errorMessageList.extend(traceErrors)

        if lastExecutionWithError:
            print("ITERATION FAILED")
            messageSize = self.getIntByVariableName(
                "VBHELPER_GDB_FUZZ_OUTPUT_MESSAGE_SIZE"
            )
            failedMessage = (
                self.getBytesByVariableName(
                    "VBHELPER_GDB_FUZZ_OUTPUT_MESSAGE", messageSize
                ).decode("ascii")
                if messageSize
                else ""
            )
            errorMessageList.append(failedMessage)
            errorMessage = "\n".join(errorMessageList)
            if self.errorMessageFiler(errorMessage):
                self.__failedExecutions += 1
                self.__fuzzModuleManager.saveLastModule(errorMessage)
                print(errorMessage, flush=True)
                return True
        return False

    @classmethod
    def __readRecords(cls, data: bytes) -> list[tuple[int, list[tuple[int, int]]]]:
        records = []
        for function, bits in struct.iter_unpack("<IQ", data):
            if function not in cls.__recordTypes:
                raise ValueError(f"unknown import trace function: {function}")
            params = []
            for valueType in cls.__recordTypes[function]:
                size = 32 if valueType in (ValueType.I32, ValueType.F32) else 64
                params.append((valueType.value, bits & ((1 << size) - 1)))
                bits >>= size
            records.append((function, params))
        return records

    def __matchesRawValue(self, valueType, actual: int, expected: int) -> bool:
        if actual == expected:
            return True
        if valueType == ValueType.F32:
            return self.__isF32NanBits(actual) and self.__isF32NanBits(expected)
        if valueType == ValueType.F64:
            return self.__isF64NanBits(actual) and self.__isF64NanBits(expected)
        return False

    def __recordsMatch(self, actual, expected) -> bool:
        if len(actual) != len(expected):
            return False
        for (actualFunction, actualParams), (expectedFunction, expectedParams) in zip(
            actual, expected
        ):
            if actualFunction != expectedFunction.value or len(actualParams) != len(
                expectedParams
            ):
                return False
            for (actualType, actualBits), (expectedType, expectedBits) in zip(
                actualParams, expectedParams
            ):
                if actualType != expectedType.value or not self.__matchesRawValue(
                    expectedType, actualBits, expectedBits
                ):
                    return False
        return True

    def __compareTrace(self, data: bytes, reference) -> list[str]:
        try:
            records = self.__readRecords(data)
        except (ValueError, struct.error) as error:
            return [f"invalid import trace: {error}"]

        return (
            []
            if self.__recordsMatch(records, reference["records"])
            else ["ordered record trace mismatch"]
        )

    @staticmethod
    def __isF32NanBits(bits: int) -> bool:
        return bits & 0x7F800000 == 0x7F800000 and bits & 0x007FFFFF != 0

    @staticmethod
    def __isF64NanBits(bits: int) -> bool:
        return (
            bits & 0x7FF0000000000000 == 0x7FF0000000000000
            and bits & 0x000FFFFFFFFFFFFF != 0
        )

    @abstractmethod
    def getIntByVariableName(self, name: str) -> int:
        pass

    @abstractmethod
    def getAddressByVariableName(self, name: str) -> int:
        pass

    @abstractmethod
    def getBytesByVariableName(self, variableName: str, size: int) -> bytes:
        pass

    @abstractmethod
    def setVariableInt(self, variableName: str, value: int) -> None:
        pass

    @abstractmethod
    def setVariableBool(self, variableName: str, value: bool) -> None:
        pass

    @abstractmethod
    def setMemoryByAddress(self, address: int, data: bytes) -> None:
        pass

    # suppress some testing errors if this function returns false
    def errorMessageFiler(self, message: str) -> bool:
        return True
