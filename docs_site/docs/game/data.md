# Game data

The game reads its data from one archive on the disc, `NICO.DAT`. The code has its name
in `IosGetMergeDataFileName` <a class="aom-src" href="aom-src:src/kernel/io/ios_get_merge_data_file_name.h#IosGetMergeDataFileName" title="The source on GitHub" aria-label="Source"></a>,
and `sheetFsInit` opens it as a stream and reads its index tables. The game then loads it in **segments** (the
stages of [Stages](stages.md) are segments), each made of **sheets**: typed tables of records the code finds by
name.

## From archive to records

```mermaid
flowchart LR
    N[("NICO.DAT")] --> SF["sheetFsInit<br/>index tables"]
    SF --> SEG["a segment<br/>sheetFsLoadSegmentIndex"]
    SEG --> T{"each sheet's type"}
    T --> NMO["loadCdNmoFile<br/>models"]
    T --> NTO["loadCdNtoFile<br/>textures"]
    T --> COL["loadCdColResFile<br/>collision"]
    T --> NSO["loadCdNsoFile<br/>shadow models"]
    T --> SKB["loadCdXffFile<br/>skeletons"]
    T --> MOT["loadCdMotionFile<br/>motions"]
    T --> NPE["load_npe_file_main / sub<br/>particles"]
    T --> SND["sound: SE, ADPCM"]
```

Each type of sheet carries the function that loads its entries; the port reaches them through
`aomcc_sheet_execEntryLoadCallback` in `link/bridges/sheet_seams.h`. The loaders for models, textures,
collision and shadows are in
`load_cd_files.h` <a class="aom-src" href="aom-src:src/manager/asset/load_cd_files.h#loadCdNmoFile" title="The source on GitHub" aria-label="Source"></a>.

| Files | What they hold | Loaded by |
|---|---|---|
| NMO | A model | `loadCdNmoFile` |
| NTO | Textures | `loadCdNtoFile` |
| NSO | Shadow models | `loadCdNsoFile` |
| SKB | A skeleton: nodes and IK chains | `loadCdXffFile` (skeleton defs) |
| ANB | A motion | `loadCdMotionFile` |
| Collision | The surfaces things stand on, grip and hit, with their [attributes](climbing.md#what-can-be-held) | `loadCdColResFile` |

The code calls collision files "ColRes"; it does not use the name CLB.

[Formats](../formats.md) will describe each file in full once the tools that write them exist.

## Fitting in 32 MB

The PlayStation 2 has 32 MB of memory for the system, the game's code and everything on screen, so the game never holds
more of the world than the land around Wander.

<figure id="memory" class="aom-shot aom-diagram" markdown style="--room: 0.5rem; --ratio: 1288 / 688; --phone: 1288 / 604; --pin1: 8.1% 57% auto 7.4%; --key1: #3e8ec7; --pin2: 8.1% 26% auto 46%; --key2: #3a9a50; --pin3: 92.2% 2.4% auto 66.8%; --key3: #d9534f; --pin4: 92.2% 66.8% auto 2.4%; --key4: #c9772b; --pin5: 92.2% 34.6% auto 34.6%; --key5: #9a72c9">

<svg viewBox="0 0 1288 688" preserveAspectRatio="xMidYMin slice" role="img" aria-label="The PlayStation 2&#x27;s 32 MB of memory as four bars of 8 MB, one below the other. The system and KERNEL take the first two and a half. The streamed area runs from there to just past the middle, 16.5 MB; its last 4 MB are free. The game&#x27;s code is two solid blocks in the third bar. The rest is filled with small pieces, with one free block near the end.">
<path d="M96 112h1152v92h-1152ZM96 234h1152v92h-1152ZM96 356h1152v92h-1152ZM96 478h1152v92h-1152Z" style="fill: none; stroke: rgba(var(--aom-ink), 0.5); stroke-width: 2px"/><text x="50" y="170">0</text><text x="50" y="292">8</text><text x="50" y="414">16</text><text x="50" y="536">24</text>
<g><path d="M96.0 112h374.1v92h-374.1Z" style="fill: var(--key); fill-opacity: 0.45; stroke: none"/></g>
<g><path d="M471.3 112h776.7v92h-776.7ZM96.0 234h365.8v92h-365.8ZM471.4 234h8.5v92h-8.5ZM480.0 234h257.9v92h-257.9Z" style="fill: var(--key); fill-opacity: 0.3; stroke: none"/><path d="M486.2 112v92M504.3 112v92M520.2 112v92M529.4 112v92M553.2 112v92M562.4 112v92M638.4 112v92M652.8 112v92M670.1 112v92M685.0 112v92M691.8 112v92M715.2 112v92M888.3 112v92M906.5 112v92M910.2 112v92M919.4 112v92M924.3 112v92M933.5 112v92M933.7 112v92M947.2 112v92M962.4 112v92M975.7 112v92M976.1 112v92M992.2 112v92M1013.8 112v92M1022.0 112v92M1027.6 112v92M1036.6 112v92M1045.2 112v92M1053.5 112v92M1163.9 112v92M1175.5 112v92M1176.7 112v92M1189.3 112v92M1207.9 112v92M149.5 234v92M168.4 234v92M193.6 234v92M193.6 234v92M210.1 234v92M228.9 234v92M242.3 234v92M247.2 234v92M263.6 234v92M263.6 234v92M275.2 234v92M275.2 234v92M330.8 234v92M332.1 234v92M345.8 234v92M345.8 234v92M374.8 234v92M374.8 234v92M406.5 234v92M406.5 234v92M436.4 234v92M442.1 234v92M452.0 234v92M480.0 234v92M502.0 234v92M502.0 234v92M529.3 234v92M529.3 234v92M539.2 234v92M568.9 234v92M591.8 234v92M591.8 234v92M611.0 234v92M616.1 234v92M624.4 234v92M624.4 234v92M690.2 234v92M690.2 234v92M706.6 234v92M706.6 234v92M716.1 234v92M722.2 234v92M730.9 234v92" style="stroke-width: 1px"/></g>
<g><path d="M470.1 112h1.2v92h-1.2ZM557.4 478h1.5v92h-1.5ZM571.7 478h1.2v92h-1.2ZM808.0 478h0.5v92h-0.5ZM1032.6 478h0.6v92h-0.6Z" style="fill: var(--key); stroke: none"/><path d="M461.8 234h9.5v92h-9.5ZM461.8 250.0L471.4 240.5M461.8 266.0L471.4 256.5M461.8 282.0L471.4 272.5M461.8 298.0L471.4 288.5M461.8 314.0L471.4 304.5M465.8 326.0L471.4 320.5M737.9 234h510.1v92h-510.1ZM737.9 250.0L753.9 234.0M737.9 266.0L769.9 234.0M737.9 282.0L785.9 234.0M737.9 298.0L801.9 234.0M737.9 314.0L817.9 234.0M741.9 326.0L833.9 234.0M757.9 326.0L849.9 234.0M773.9 326.0L865.9 234.0M789.9 326.0L881.9 234.0M805.9 326.0L897.9 234.0M821.9 326.0L913.9 234.0M837.9 326.0L929.9 234.0M853.9 326.0L945.9 234.0M869.9 326.0L961.9 234.0M885.9 326.0L977.9 234.0M901.9 326.0L993.9 234.0M917.9 326.0L1009.9 234.0M933.9 326.0L1025.9 234.0M949.9 326.0L1041.9 234.0M965.9 326.0L1057.9 234.0M981.9 326.0L1073.9 234.0M997.9 326.0L1089.9 234.0M1013.9 326.0L1105.9 234.0M1029.9 326.0L1121.9 234.0M1045.9 326.0L1137.9 234.0M1061.9 326.0L1153.9 234.0M1077.9 326.0L1169.9 234.0M1093.9 326.0L1185.9 234.0M1109.9 326.0L1201.9 234.0M1125.9 326.0L1217.9 234.0M1141.9 326.0L1233.9 234.0M1157.9 326.0L1248.0 235.9M1173.9 326.0L1248.0 251.9M1189.9 326.0L1248.0 267.9M1205.9 326.0L1248.0 283.9M1221.9 326.0L1248.0 299.9M1237.9 326.0L1248.0 315.9M96.0 356h68.1v92h-68.1ZM96.0 372.0L112.0 356.0M96.0 388.0L128.0 356.0M96.0 404.0L144.0 356.0M96.0 420.0L160.0 356.0M96.0 436.0L164.1 367.9M100.0 448.0L164.1 383.9M116.0 448.0L164.1 399.9M132.0 448.0L164.1 415.9M148.0 448.0L164.1 431.9M164.0 448.0L164.1 447.9M576.9 478h48.7v92h-48.7ZM576.9 494.0L592.9 478.0M576.9 510.0L608.9 478.0M576.9 526.0L624.9 478.0M576.9 542.0L625.6 493.3M576.9 558.0L625.6 509.3M580.9 570.0L625.6 525.3M596.9 570.0L625.6 541.3M612.9 570.0L625.6 557.3M674.3 478h9.4v92h-9.4ZM674.3 494.0L683.7 484.6M674.3 510.0L683.7 500.6M674.3 526.0L683.7 516.6M674.3 542.0L683.7 532.6M674.3 558.0L683.7 548.6M678.3 570.0L683.7 564.6M1036.1 478h193.9v92h-193.9ZM1036.1 494.0L1052.1 478.0M1036.1 510.0L1068.1 478.0M1036.1 526.0L1084.1 478.0M1036.1 542.0L1100.1 478.0M1036.1 558.0L1116.1 478.0M1040.1 570.0L1132.1 478.0M1056.1 570.0L1148.1 478.0M1072.1 570.0L1164.1 478.0M1088.1 570.0L1180.1 478.0M1104.1 570.0L1196.1 478.0M1120.1 570.0L1212.1 478.0M1136.1 570.0L1228.1 478.0M1152.1 570.0L1230.0 492.1M1168.1 570.0L1230.0 508.1M1184.1 570.0L1230.0 524.1M1200.1 570.0L1230.0 540.1M1216.1 570.0L1230.0 556.1" style="stroke-width: 2px"/></g>
<g><path d="M321.9 356h191.6v92h-191.6ZM576.3 356h219.3v92h-219.3Z" style="fill: var(--key); fill-opacity: 0.95; stroke: none"/></g>
<g><path d="M164.1 356h157.7v92h-157.7ZM513.5 356h62.8v92h-62.8ZM795.6 356h19.1v92h-19.1ZM814.7 356h1.6v92h-1.6ZM816.2 356h47.4v92h-47.4ZM863.6 356h14.1v92h-14.1ZM877.8 356h30.2v92h-30.2ZM908.0 356h2.4v92h-2.4ZM910.4 356h0.9v92h-0.9ZM911.3 356h0.3v92h-0.3ZM911.6 356h0.3v92h-0.3ZM911.9 356h0.9v92h-0.9ZM912.9 356h3.8v92h-3.8ZM916.7 356h119.0v92h-119.0ZM1035.7 356h0.7v92h-0.7ZM1036.5 356h0.3v92h-0.3ZM1036.8 356h1.3v92h-1.3ZM1038.1 356h1.9v92h-1.9ZM1040.0 356h1.1v92h-1.1ZM1041.2 356h0.6v92h-0.6ZM1041.8 356h1.3v92h-1.3ZM1043.1 356h3.1v92h-3.1ZM1046.2 356h0.5v92h-0.5ZM1046.7 356h1.9v92h-1.9ZM1048.7 356h12.8v92h-12.8ZM1061.5 356h0.2v92h-0.2ZM1061.7 356h1.8v92h-1.8ZM1063.5 356h2.0v92h-2.0ZM1065.5 356h3.8v92h-3.8ZM1069.4 356h4.9v92h-4.9ZM1074.3 356h1.7v92h-1.7ZM1076.1 356h3.7v92h-3.7ZM1079.9 356h6.8v92h-6.8ZM1086.7 356h2.6v92h-2.6ZM1089.3 356h5.1v92h-5.1ZM1094.5 356h1.5v92h-1.5ZM1096.0 356h2.0v92h-2.0ZM1098.0 356h0.8v92h-0.8ZM1098.8 356h1.3v92h-1.3ZM1100.1 356h3.0v92h-3.0ZM1103.1 356h0.3v92h-0.3ZM1103.4 356h1.0v92h-1.0ZM1104.6 356h2.4v92h-2.4ZM1107.0 356h0.8v92h-0.8ZM1107.8 356h1.1v92h-1.1ZM1108.9 356h1.0v92h-1.0ZM1109.9 356h1.5v92h-1.5ZM1111.3 356h0.6v92h-0.6ZM1111.9 356h1.0v92h-1.0ZM1113.0 356h0.3v92h-0.3ZM1113.3 356h8.0v92h-8.0ZM1121.3 356h12.5v92h-12.5ZM1133.8 356h3.8v92h-3.8ZM1137.6 356h0.4v92h-0.4ZM1138.0 356h1.2v92h-1.2ZM1139.2 356h0.5v92h-0.5ZM1139.7 356h0.2v92h-0.2ZM1139.9 356h0.7v92h-0.7ZM1140.6 356h0.6v92h-0.6ZM1141.2 356h13.7v92h-13.7ZM1155.0 356h2.8v92h-2.8ZM1157.9 356h3.8v92h-3.8ZM1161.7 356h0.6v92h-0.6ZM1162.3 356h0.8v92h-0.8ZM1163.1 356h0.4v92h-0.4ZM1163.6 356h7.9v92h-7.9ZM1171.4 356h1.0v92h-1.0ZM1172.5 356h0.7v92h-0.7ZM1173.2 356h0.2v92h-0.2ZM1173.5 356h4.9v92h-4.9ZM1178.4 356h1.1v92h-1.1ZM1179.5 356h6.9v92h-6.9ZM1186.5 356h0.8v92h-0.8ZM1187.3 356h4.3v92h-4.3ZM1191.6 356h0.2v92h-0.2ZM1191.8 356h2.5v92h-2.5ZM1194.4 356h2.8v92h-2.8ZM1197.2 356h4.1v92h-4.1ZM1201.3 356h2.0v92h-2.0ZM1203.3 356h0.8v92h-0.8ZM1204.1 356h14.0v92h-14.0ZM1218.1 356h29.9v92h-29.9ZM96.0 478h2.5v92h-2.5ZM98.5 478h5.5v92h-5.5ZM104.0 478h10.7v92h-10.7ZM114.8 478h14.5v92h-14.5ZM129.3 478h0.6v92h-0.6ZM129.9 478h2.4v92h-2.4ZM132.4 478h0.8v92h-0.8ZM133.2 478h5.0v92h-5.0ZM138.2 478h12.2v92h-12.2ZM150.4 478h3.5v92h-3.5ZM153.9 478h0.3v92h-0.3ZM154.3 478h1.1v92h-1.1ZM155.3 478h1.7v92h-1.7ZM157.0 478h4.7v92h-4.7ZM161.7 478h3.3v92h-3.3ZM165.1 478h1.6v92h-1.6ZM166.7 478h1.3v92h-1.3ZM168.0 478h1.6v92h-1.6ZM169.7 478h1.8v92h-1.8ZM171.6 478h1.1v92h-1.1ZM172.6 478h26.6v92h-26.6ZM199.2 478h17.4v92h-17.4ZM216.6 478h0.2v92h-0.2ZM216.9 478h2.7v92h-2.7ZM219.6 478h0.3v92h-0.3ZM219.9 478h0.3v92h-0.3ZM220.3 478h2.4v92h-2.4ZM222.7 478h0.8v92h-0.8ZM223.5 478h0.8v92h-0.8ZM224.3 478h0.7v92h-0.7ZM225.1 478h1.0v92h-1.0ZM226.0 478h0.4v92h-0.4ZM226.4 478h0.3v92h-0.3ZM226.7 478h0.3v92h-0.3ZM227.0 478h0.7v92h-0.7ZM227.7 478h0.5v92h-0.5ZM228.3 478h0.3v92h-0.3ZM228.6 478h0.3v92h-0.3ZM229.0 478h0.5v92h-0.5ZM229.5 478h0.5v92h-0.5ZM230.1 478h0.2v92h-0.2ZM230.4 478h0.5v92h-0.5ZM231.0 478h0.7v92h-0.7ZM231.7 478h0.2v92h-0.2ZM231.8 478h0.6v92h-0.6ZM232.5 478h0.3v92h-0.3ZM232.9 478h0.5v92h-0.5ZM233.3 478h0.7v92h-0.7ZM234.1 478h1.9v92h-1.9ZM236.0 478h0.6v92h-0.6ZM236.6 478h0.8v92h-0.8ZM237.4 478h1.1v92h-1.1ZM238.6 478h1.6v92h-1.6ZM240.2 478h2.4v92h-2.4ZM242.6 478h0.4v92h-0.4ZM243.0 478h0.2v92h-0.2ZM243.3 478h1.0v92h-1.0ZM244.3 478h0.5v92h-0.5ZM244.8 478h2.0v92h-2.0ZM246.8 478h0.2v92h-0.2ZM247.0 478h0.2v92h-0.2ZM247.2 478h2.5v92h-2.5ZM249.8 478h1.4v92h-1.4ZM251.3 478h0.2v92h-0.2ZM251.5 478h0.6v92h-0.6ZM252.1 478h0.3v92h-0.3ZM252.4 478h0.4v92h-0.4ZM252.9 478h0.8v92h-0.8ZM253.8 478h1.6v92h-1.6ZM255.4 478h0.2v92h-0.2ZM255.7 478h0.2v92h-0.2ZM255.9 478h0.4v92h-0.4ZM256.3 478h2.4v92h-2.4ZM258.7 478h0.5v92h-0.5ZM259.2 478h0.2v92h-0.2ZM259.4 478h0.5v92h-0.5ZM260.1 478h10.7v92h-10.7ZM270.7 478h0.2v92h-0.2ZM271.0 478h2.6v92h-2.6ZM273.6 478h218.9v92h-218.9ZM492.7 478h3.1v92h-3.1ZM495.9 478h0.7v92h-0.7ZM496.7 478h0.2v92h-0.2ZM496.9 478h0.2v92h-0.2ZM497.2 478h0.4v92h-0.4ZM497.6 478h0.4v92h-0.4ZM498.0 478h11.0v92h-11.0ZM509.1 478h0.5v92h-0.5ZM509.6 478h1.6v92h-1.6ZM511.2 478h0.2v92h-0.2ZM511.4 478h0.9v92h-0.9ZM512.3 478h1.1v92h-1.1ZM513.6 478h0.6v92h-0.6ZM514.2 478h0.9v92h-0.9ZM515.3 478h2.2v92h-2.2ZM517.5 478h0.5v92h-0.5ZM518.0 478h0.8v92h-0.8ZM518.8 478h1.5v92h-1.5ZM520.3 478h0.3v92h-0.3ZM520.7 478h4.6v92h-4.6ZM525.3 478h19.8v92h-19.8ZM545.3 478h0.3v92h-0.3ZM545.7 478h1.1v92h-1.1ZM546.8 478h0.3v92h-0.3ZM547.0 478h2.8v92h-2.8ZM549.8 478h0.8v92h-0.8ZM550.6 478h0.2v92h-0.2ZM551.5 478h1.8v92h-1.8ZM553.3 478h4.1v92h-4.1ZM558.9 478h0.7v92h-0.7ZM559.6 478h0.6v92h-0.6ZM560.3 478h1.7v92h-1.7ZM562.0 478h0.2v92h-0.2ZM562.1 478h1.8v92h-1.8ZM563.9 478h0.3v92h-0.3ZM564.2 478h0.8v92h-0.8ZM565.1 478h0.6v92h-0.6ZM565.7 478h0.3v92h-0.3ZM566.1 478h0.2v92h-0.2ZM566.3 478h0.2v92h-0.2ZM566.5 478h0.5v92h-0.5ZM567.1 478h0.3v92h-0.3ZM567.3 478h4.4v92h-4.4ZM572.9 478h0.5v92h-0.5ZM573.5 478h1.0v92h-1.0ZM574.7 478h2.0v92h-2.0ZM576.6 478h0.2v92h-0.2ZM625.6 478h48.7v92h-48.7ZM683.7 478h0.6v92h-0.6ZM684.3 478h1.2v92h-1.2ZM685.6 478h0.2v92h-0.2ZM685.7 478h0.6v92h-0.6ZM686.4 478h0.4v92h-0.4ZM686.8 478h2.9v92h-2.9ZM689.7 478h0.2v92h-0.2ZM690.0 478h1.1v92h-1.1ZM691.1 478h0.7v92h-0.7ZM691.9 478h0.6v92h-0.6ZM692.5 478h0.2v92h-0.2ZM692.7 478h3.1v92h-3.1ZM695.8 478h0.6v92h-0.6ZM696.4 478h0.3v92h-0.3ZM696.8 478h0.5v92h-0.5ZM697.3 478h0.4v92h-0.4ZM697.7 478h0.3v92h-0.3ZM698.1 478h0.5v92h-0.5ZM698.6 478h0.5v92h-0.5ZM699.0 478h0.3v92h-0.3ZM699.4 478h0.2v92h-0.2ZM699.6 478h0.9v92h-0.9ZM700.6 478h0.2v92h-0.2ZM700.8 478h0.6v92h-0.6ZM701.4 478h0.3v92h-0.3ZM701.8 478h0.2v92h-0.2ZM702.0 478h0.3v92h-0.3ZM702.4 478h0.2v92h-0.2ZM702.6 478h0.6v92h-0.6ZM703.2 478h0.6v92h-0.6ZM703.8 478h3.1v92h-3.1ZM706.9 478h0.3v92h-0.3ZM707.2 478h0.8v92h-0.8ZM708.0 478h1.6v92h-1.6ZM709.6 478h0.5v92h-0.5ZM710.1 478h0.3v92h-0.3ZM710.4 478h0.3v92h-0.3ZM710.6 478h0.3v92h-0.3ZM711.0 478h0.5v92h-0.5ZM711.5 478h0.8v92h-0.8ZM712.3 478h2.1v92h-2.1ZM714.4 478h0.2v92h-0.2ZM714.6 478h0.4v92h-0.4ZM715.1 478h1.5v92h-1.5ZM716.7 478h3.4v92h-3.4ZM720.1 478h0.5v92h-0.5ZM720.6 478h0.2v92h-0.2ZM720.8 478h0.5v92h-0.5ZM721.3 478h3.1v92h-3.1ZM724.5 478h0.5v92h-0.5ZM725.0 478h0.2v92h-0.2ZM725.6 478h0.5v92h-0.5ZM726.1 478h0.8v92h-0.8ZM726.9 478h0.2v92h-0.2ZM727.1 478h0.8v92h-0.8ZM728.0 478h0.4v92h-0.4ZM728.4 478h0.2v92h-0.2ZM728.6 478h43.5v92h-43.5ZM772.1 478h1.2v92h-1.2ZM773.3 478h0.2v92h-0.2ZM773.6 478h0.3v92h-0.3ZM773.9 478h0.5v92h-0.5ZM774.4 478h0.2v92h-0.2ZM774.6 478h0.5v92h-0.5ZM775.2 478h0.7v92h-0.7ZM775.9 478h0.2v92h-0.2ZM776.1 478h0.4v92h-0.4ZM776.5 478h0.3v92h-0.3ZM776.9 478h2.7v92h-2.7ZM779.5 478h7.9v92h-7.9ZM787.5 478h4.6v92h-4.6ZM792.2 478h4.3v92h-4.3ZM796.5 478h11.5v92h-11.5ZM808.5 478h0.3v92h-0.3ZM808.8 478h0.3v92h-0.3ZM809.3 478h0.6v92h-0.6ZM809.9 478h2.3v92h-2.3ZM812.1 478h0.6v92h-0.6ZM812.8 478h1.0v92h-1.0ZM813.7 478h0.6v92h-0.6ZM814.3 478h0.9v92h-0.9ZM815.2 478h4.1v92h-4.1ZM819.3 478h0.3v92h-0.3ZM819.7 478h0.8v92h-0.8ZM820.5 478h0.6v92h-0.6ZM821.1 478h0.7v92h-0.7ZM821.8 478h2.8v92h-2.8ZM824.7 478h5.3v92h-5.3ZM829.9 478h6.1v92h-6.1ZM836.1 478h0.6v92h-0.6ZM836.7 478h1.6v92h-1.6ZM838.3 478h1.7v92h-1.7ZM840.0 478h1.7v92h-1.7ZM841.8 478h55.4v92h-55.4ZM897.2 478h1.9v92h-1.9ZM899.2 478h0.2v92h-0.2ZM899.4 478h0.9v92h-0.9ZM900.4 478h3.4v92h-3.4ZM903.9 478h1.0v92h-1.0ZM905.0 478h4.0v92h-4.0ZM909.0 478h4.5v92h-4.5ZM913.5 478h2.5v92h-2.5ZM916.0 478h51.1v92h-51.1ZM967.1 478h4.2v92h-4.2ZM971.4 478h58.4v92h-58.4ZM1029.8 478h1.8v92h-1.8ZM1031.6 478h0.4v92h-0.4ZM1032.1 478h0.3v92h-0.3ZM1032.4 478h0.2v92h-0.2ZM1033.2 478h0.2v92h-0.2ZM1033.5 478h2.7v92h-2.7Z" style="fill: var(--key); fill-opacity: 0.4; stroke: none"/><path d="M164.1 356v92M182.1 356v92M195.3 356v92M258.3 356v92M258.3 356v92M321.3 356v92M513.5 356v92M522.6 356v92M522.6 356v92M541.3 356v92M553.9 356v92M568.9 356v92M835.7 356v92M855.5 356v92M879.6 356v92M893.2 356v92M956.2 356v92M970.6 356v92M970.6 356v92M990.0 356v92M1015.5 356v92M1024.6 356v92M1204.2 356v92M1217.3 356v92M181.4 478v92M193.2 478v92M199.3 478v92M216.2 478v92M299.4 478v92M328.4 478v92M328.4 478v92M348.0 478v92M625.6 478v92M636.0 478v92M728.7 478v92M739.6 478v92M971.4 478v92M982.1 478v92" style="stroke-width: 1px"/></g>
</svg>
<svg viewBox="0 0 1288 688" aria-hidden="true">
<g><path d="M325 56L283 169"/><circle cx="283" cy="169"/></g>
<g><path d="M773 56L758 169"/><circle cx="758" cy="169"/></g>
<g><path d="M1059 634L1133 535"/><circle cx="1133" cy="535"/></g>
<g><path d="M229 634L408 413"/><circle cx="408" cy="413"/></g>
<g><path d="M644 634L730 535"/><circle cx="730" cy="535"/></g>
</svg>

- System and KERNEL
- Streamed data
- Free
- The game's code
- All the rest

<figcaption markdown>

The PlayStation 2's 32 MB while Wander stands in the shrine, each bar 8 MB. Read from a memory dump of the preview disc running in an emulator; the finished game is laid out the same way, with slightly different sizes.

</figcaption>
</figure>

KERNEL starts first and takes the rest of memory as one **heap** (`iosInitMallocSystem`
<a class="aom-src" href="aom-src:src/kernel/memory/heap_partition.h#iosInitMallocSystem" title="The source on GitHub" aria-label="Source"></a>). It cuts a large piece off its start for the
files that come and go with the land: models, textures, collision, skeletons and the pieces of terrain. The code calls
it the garbage partition, because the [garbage collector](tick.md) slides its blocks together when gaps open between
them. The other parts of the game's code, MANAGER and GAMECORE, are loaded into the heap like any other block, beside
the game's definitions and everything made while it runs.

In the picture, in MB:

| Part | Size |
|---|---|
| System and KERNEL | 2.6 |
| The streamed area | 13.9, of which 4.1 are free |
| MANAGER and GAMECORE | 2.9 |
| Everything else in the heap | 10.7 |
| Free in the heap | 1.8 |
| Above the heap | 0.1 |

The finished game gives the streamed area 13.6 MB instead of 13.9, and its MANAGER and GAMECORE are about 0.2 MB larger
than the preview's.

The port keeps the same heap and the same rules but makes it larger, so more land can stay loaded: see
[Increased draw distance](../play/enhancements.md#increased-draw-distance).

## Definitions

Sheets also hold the game's **definitions**: records that code looks up by name, never by address. Some of the most
used:

| Prefix | What it names |
|---|---|
| `SH_` | A sheet itself |
| `ScriptCtrlDef_` | A control status, such as `ScriptCtrlDef_SCRPlayerJump` |
| `ScrIntrDef_` | A script interrupt, such as `ScrIntrDef_DEAD_BOSS` |
| `ControlMode_` | A character's control mode |
| `SkelFocusDef_` | A named skeleton node, such as `SkelFocusDef_PLAYER_HEAD` |
| `MotionKind_` | A kind of motion |

An object definition (`_GameObject`, `_ScriptCharObjDef`) ties the rest together: its skeleton, collision, start
motion and start function. [A colossus](colossus.md) walks through one.

## NICO scripts

Much of the game runs in **script objects**: a colossus and the stage streaming thread are two.
`initScriptSystem` sets up 16 groups of them, and each tick `execScript`
runs every object's thread (see [One frame](tick.md)). The script functions come in kinds:

- **commands**: `SCRFunc...`, small functions that change the game (`SCRFuncSetGripDamage`, `SCRFuncKnightSetWalk`);
- **conditions**: `SCRCondition...`, tests that read it (`SCRConditionLessPlayerGrip`);
- **control statuses**: named states, set with `CharaCtrlSetScriptCtrlStatus`;
- **interrupts**: signals (`scriptIntrSignal`) that make a script waiting on one jump to its handler, as
  `st_boss_status` does for `ScrIntrDef_DEAD_BOSS`.

The commands and conditions are ported in `src/gamecore/script/scr_func/` and `src/gamecore/script/scr_condition/`.

## Reaching the data from a mod

A mod reads and writes the loaded data through the game's named globals and struct views; see
[Game data](../tutorials/game-data.md) for the tutorial and [Cells](../reference/data/cells.md) and
[Struct views](../reference/data/views.md) for every name.
