*** Comments ***
Renode smoke test (SR-CI-1): boot, banner and the console. A reply follows
the previous prompt on the same line, so the keywords allow "> " before it.

    renode-test renode/smoke.robot --variable ELF:$PWD/build/zephyr/zephyr.elf --variable VERSION:0.1.0

*** Variables ***
${ELF}              ${CURDIR}/../build/zephyr/zephyr.elf
${VERSION}          0.1.0
${PLATFORM}         @${CURDIR}/dummy.repl


*** Keywords ***
Create Machine
    Execute Command    mach create "dummy"
    Execute Command    machine LoadPlatformDescription ${PLATFORM}
    Execute Command    $bin=@${ELF}
    Execute Command    macro reset "sysbus LoadELF $bin"
    Execute Command    runMacro $reset
    ${con}=    Create Terminal Tester    sysbus.usart3    timeout=10
    Set Test Variable    ${CON}    ${con}

Boot
    Create Machine
    Start Emulation
    Wait For Line On Uart    dummy-device ready (fw ${VERSION})    testerId=${CON}

Console Should Answer
    [Arguments]    ${command}    ${reply}
    Write Line To Uart    ${command}    testerId=${CON}    waitForEcho=false
    Wait For Line On Uart    ^(> )*${reply}    testerId=${CON}    treatAsRegex=true


*** Test Cases ***
Boots And Answers On The Console
    Boot

    Console Should Answer    help    commands: help, version, status, reboot$
    Console Should Answer    version    fw=${VERSION} hw=1$
    Console Should Answer    status    state=running uptime=\\d+\\.\\d boots=1$
    Console Should Answer    nope    ERR 1 unknown command 'nope'$

Reboots On Request
    Boot
    Console Should Answer    reboot    rebooting$
    Wait For Line On Uart    dummy-device ready (fw ${VERSION})    testerId=${CON}
    Console Should Answer    status    state=running uptime=\\d+\\.\\d boots=1$
