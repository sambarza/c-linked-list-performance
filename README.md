# Playing with optimization
Generating a linked list with 100.000.000 nodes.

- not_optimized: 100.000.000 malloc requests
- optimized: 1 single malloc request for the whole list
- optimized for M1 cpu: leveraging the CPU cache

## Results
```
~/t/t/linked-list-perf   main ±  time ./not_optimized 
Preparing to create 100000000 people...
Finished creating 100000000 people.

________________________________________________________
Executed in    9.35 secs    fish           external
   usr time    8.95 secs    0.38 millis    8.94 secs
   sys time    0.36 secs    1.99 millis    0.35 secs

 ~/t/t/linked-list-perf   main ±  time ./optimized 
=== First 5 persons ===
Name0
Name1
Name2
Name3
Name4

=== Last 5 persons ===
Name99999995
Name99999996
Name99999997
Name99999998
Name99999999

Counting nodes...
Total nodes: 100000000

________________________________________________________
Executed in    1.24 secs      fish           external
   usr time  917.30 millis    0.37 millis  916.94 millis
   sys time  267.30 millis    1.98 millis  265.32 millis

 ~/t/t/linked-list-perf   main ±  time ./optimized_m1
=== First 5 persons ===
Name0
Name1
Name2
Name3
Name4

=== Last 5 persons ===
Name99999995
Name99999996
Name99999997
Name99999998
Name99999999

Counting nodes...
Total nodes: 100000000

________________________________________________________
Executed in  931.03 millis    fish           external
   usr time  693.06 millis  175.00 micros  692.89 millis
   sys time  222.43 millis  799.00 micros  221.63 millis
```