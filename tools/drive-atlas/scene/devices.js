const fd='https://www.polprog.net/blog/fdalign/',fd5='https://www.bitsavers.org/pdf/tandon/TM100-1_TM100-2_48TPI_Operating_and_Service_Manuals_1983.pdf#page=65',
hdd='https://www.raviprak.com/research/linux/hdd/hdd-disassembly.html',dvd='https://www.pasonisan.com/pc-optical/dvd-top.html',cd='https://www.katsura-opto.com/en/archives/1379',lay='https://nvlpubs.nist.gov/nistpubs/legacy/sp/NISTspecialpublication500-252.pdf#page=15';
const devices=[
['3½″ floppy','Lead screw','A stepper positions the paired heads over the flexible disk. The stator stays fixed beneath the rotating hub.',42,300,fd],
['5¼″ floppy','Belt drive','Select Spindle to reveal the small drive pulley and belt. A separate stepper positions the carriage.',65,300,fd5],
['Hard disk · rotary','Rotary voice coil','The copper coil and head stack pivot together. A slider rides above each active platter surface.',47.5,5400,hdd],
['Hard disk · stepper','Band actuator','An open-loop stepper pulls a band to position the head stack. This is a conceptual mechanism, with the band path simplified.',65,3600,'https://oldpc.su/articles/hdd/files/Seagate%20ST506%20-%20Service%20Manual%20-%20May82.pdf#page=46'],
['Zip cartridge','Linear voice coil','A linear coil positions the opposing heads. The removable disk is shown with its upper shell cut away.',45,2941,'https://www.ifixit.com/Teardown/Iomega+Z100S2+Teardown/131966'],
['Magneto-optical','Optical head + bias field','The objective below the disk shares a radius with the magnetic head above it. Heating allows the local magnetic orientation to change.',43,3000,'https://patents.google.com/patent/JPH05182207A/en'],
...['CD-ROM','CD-R','CD-RW','DVD-ROM','DVD-R','DVD-RW','DVD-RAM'].map(n=>[n,'Optical pickup','A sled carries the objective beneath the disc. The cutaway exposes its fine focus and radial tracking stage. '+(n.startsWith('CD')?'CD uses infrared light.':'DVD uses red light.'),60,n.startsWith('CD')?480:1389,n.endsWith('ROM')?(n[0]=='C'?cd:dvd):lay])];
devices.forEach((v,i)=>$('device').add(new Option(v[0],i)));
