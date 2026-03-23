#include <iostream>
#include <string>
#include <vector>
#include <algorithm>
#include <tgmath.h>
#include <fstream>
#include <map>
#include <iomanip>

std::ofstream outputFile("output.txt");
int REPLACELRU = 0;
int REPLACEFIFO = 1;
int REPLACEOPT = 2;

bool Inclusive = 0;

std::string replacePolicyName;
std::string inclsuivePolicyName;

// Global statistics because I am lazy

int L1READS = 0;
int L1MISSES = 0;
int L1WRITES = 0;
int L1WRITEMISS = 0;
double L1MISSRATE = 0;
int L1WRITEBACKS = 0;

int L2READS = 0;
int L2MISSES = 0;
int L2WRITES = 0;
int L2WRITEMISS = 0;
double L2MISSRATE = 0;
int L2WRITEBACKS = 0;

int TOTALMEMORYTRAFFIC = 0;


struct block{
	std::string fullMemory;
	std::string tag;
	unsigned int index;
	bool dirty;
	std::string victim;
	int LRU;
    unsigned int priority;
	bool valid;
};



class Cache {
	public:
	unsigned int level;
	unsigned int size;
	unsigned int assoc;
	unsigned int blocksize;
	unsigned int sets;
    int replacement;
	std::vector<std::vector<block*>> contents;

	public: Cache(unsigned int level, unsigned int size, unsigned int assoc, unsigned int blocksize,int replacement){
		this->level = level;
		this->size = size;
		this->assoc = assoc;
		this->blocksize = blocksize;
        this->replacement = replacement;
		if (size != 0)
		{
			this->sets = size / (assoc * blocksize);
			if ((assoc * blocksize) >= size)
				this->sets = 1;
		}
		for (int i = 0; i < sets; i++)
		{
			std::vector<block*> assocBlock;
			for (int j = 0; j < assoc;j++)
			{
				
				block* temp = new block;
				temp->fullMemory = "0";
				temp->tag = "0";
				temp->index = 0;
				temp->dirty = false;
				temp->victim = "";
				temp->valid = 1;
				assocBlock.push_back(temp);
			}
			contents.push_back(assocBlock);
		}
	}



	public: ~Cache()
	{
		for (int i = 0; i < contents.size();i++)
		{
			for (int j = 0; j < assoc; j++)
			{
				if (contents[i][j] != NULL)
				{
					delete(contents[i][j]);
					contents[i][j] = NULL;

				}
			}
		}
	}


	public: int getlevel()
	{
		return level;
	}

	public: void printCacheFile()
	{
		std::cout << "===== L"<<level<<" contents =====\n";
		for(int i = 0; i < sets;i++)
		{
			if (i < 10)
				std::cout << "Set     "<<i<<":     ";
			else if (i < 100)
				std::cout << "Set     "<<i<<":    ";
			else
				std::cout << "Set     "<<i<<":   ";

			for (block* it: contents[i])
			{
				std::cout<<" "<< it->tag<<" ";
				if (it->dirty)
					std::cout << "D  ";
				else
					std::cout << "   ";
			}
			if (contents[0].size() > 2)
				std::cout << " ";
			std::cout << "\n";
		}



	}

	public: std::string getMemWithoutOffset(std::string instruction)
	{
		std::string memoryBinary = hexToBinary(instruction);

		unsigned int indexBits = log2(sets);
		unsigned int offsetBits = log2(blocksize);
		unsigned int tagBits = 32-indexBits-offsetBits;

		std::string partial = memoryBinary.substr(0,tagBits+indexBits);
		while(partial.length() < 32)
			partial += "0";

		std::string temp = binaryToHex(partial);


		return temp;
	}

	private: std::string hexToBinary(std::string hexCode)
	{
		std::string res = "";
		int leadingZeros = (8 - hexCode.length()) * 4;
		for (int i = 0; i < leadingZeros; i++)
		{
			res += "0";
		}
		for(int i = 0; i < hexCode.length(); i++)
		{
			char c = hexCode[i];
			switch(toupper(c))
			{
				case '0': res += "0000"; break;
				case '1': res += "0001"; break;
				case '2': res += "0010"; break;
				case '3': res += "0011"; break;
				case '4': res += "0100"; break;
				case '5': res += "0101"; break;
				case '6': res += "0110"; break;
				case '7': res += "0111"; break;
				case '8': res += "1000"; break;
				case '9': res += "1001"; break;
				case 'A': res += "1010"; break;
				case 'B': res += "1011"; break;
				case 'C': res += "1100"; break;
				case 'D': res += "1101"; break;
				case 'E': res += "1110"; break;
				case 'F': res += "1111"; break;
			}
		}
		return res;
	}

	private: std::string binaryToHex(std::string binaryCode)
	{
		unsigned int tempNum = stoi(binaryCode,0,2);
		std::string res = "";
		while(tempNum > 0)
		{
			int i = tempNum % 16;
			switch(i)
			{
				case 10: res.insert(0,"a"); break;
				case 11: res.insert(0,"b"); break;
				case 12: res.insert(0,"c"); break;
				case 13: res.insert(0,"d"); break;
				case 14: res.insert(0,"e"); break;
				case 15: res.insert(0,"f"); break;
				default: res.insert(0,std::to_string(i))  ; break;
			}
			tempNum = tempNum/16;
		}
		return res;
	}

	public: void decodeCache(std::string memoryAddressHex, block* curBlock)
	{
		if (memoryAddressHex.find('(') != std::string::npos)
			memoryAddressHex = memoryAddressHex.substr(0,7);
		std::string memoryBinary = hexToBinary(memoryAddressHex);

		unsigned int indexBits = log2(sets);
		unsigned int offsetBits = log2(blocksize);
		unsigned int tagBits = 32-indexBits-offsetBits;

		curBlock->tag = binaryToHex(memoryBinary.substr(0,tagBits));
		if (indexBits == 0)
		{
			curBlock->index = 0;
			return;
		}
		curBlock->index = stoi(memoryBinary.substr(tagBits,indexBits),0,2);
	}

	private: bool compareBlock(block a, block b)
	{
		if (a.tag.compare(b.tag))
			return 0;
		return 1;
	}

    private: void updatePriority(int index)
	{
		for (block* curBlock: contents[index])
			curBlock->priority--;
	}

    private: unsigned int getMinPriority(std::vector<block*> wholeBlock,int* indexOfHit)
	{
		unsigned int min = 100000;
		for (int i = 0; i < wholeBlock.size();i++)
		{
			if (wholeBlock[i]->priority < min)
			{
				min = wholeBlock[i]->priority;
				*indexOfHit = i;
			}

		}
		return min;
	}

	private: unsigned int getMaxPriority(std::vector<block*> wholeBlock,int* indexOfHit)
	{
		unsigned int max = 0;
		for (int i = 0; i < wholeBlock.size();i++)
		{

			if (wholeBlock[i]->priority > max)
			{
				max = wholeBlock[i]->priority;
				*indexOfHit = i;
			}

		}
		return max;
	}

    private: void replaceFIFO(int index, block* replacementBlock)
	{
		int assocIndex;
		if (compulsoryMiss(index,&assocIndex))
		{
			replacementBlock->victim = "none\n";
			copyContents(contents[index][assocIndex],replacementBlock);
			updatePriority(index);
		}
		else
		{
			getMinPriority(contents[index],&assocIndex);
			std::string victim = "Something but unknown";
			
			std::string memory = contents[index][assocIndex]->fullMemory;
			std::string tag = contents[index][assocIndex]->tag;
			std::string dirty = "";
			if(contents[index][assocIndex]->dirty)
				dirty = "dirty";
			else
				dirty = "clean";
			victim = memory + " (tag " + tag + ", index " + std::to_string(index) + ", " + dirty + ")\n";
			replacementBlock->victim = victim;
			copyContents(contents[index][assocIndex],replacementBlock);
			updatePriority(index);
		}
	}


	private: bool searchBlock(block a, std::vector<block*> wholeBlock, int* indexOfHit)
	{
		int i = 0;
		for (block* toCheck: wholeBlock)
		{
			if (compareBlock(a,*toCheck))
			{
				if (indexOfHit != nullptr)
					*indexOfHit = i;
				if (toCheck->valid == false)
					continue;
				return true;
			}
			i++;
		}
		return false;
	}

	private: bool compulsoryMiss(int index, int* indexOfHit)
	{
		block temp;
		temp.tag = "0";
		if (searchBlock(temp,contents[index],indexOfHit))
		{
			return true;
		}
		int i = 0;
		for (block* toCheck: contents[index])
		{
			if (toCheck-> valid == false)
			{
				*indexOfHit = i;
				return true;
			}
			i++;
		}
		return false;
	}
	
	private: void copyContents(block* dest, block* toCopy)
	{
		dest->dirty = toCopy->dirty;
		dest->tag = toCopy->tag;
		dest->index = toCopy->index;
		dest->fullMemory = toCopy->fullMemory;
		dest->victim = toCopy->victim;
		dest->LRU = 0;
        dest->priority = contents[0].size();
		dest->valid = 1;
	}

	private: void copyContentsOPT(block* dest, block* toCopy,int OPTStuff)
	{
		dest->dirty = toCopy->dirty;
		dest->tag = toCopy->tag;
		dest->index = toCopy->index;
		dest->fullMemory = toCopy->fullMemory;
		dest->victim = toCopy->victim;
		dest->LRU = 0;
        dest->priority = OPTStuff;
		dest->valid = 1;
	}

	private: void updateLRU(int index)
	{
		for (block* curBlock: contents[index])
			curBlock->LRU++;
	}

	private: int getLRUIndex(int index)
	{
		int max = 0;
		int i = 0;
		int maxIndex = 0;

		for (block* curBlock:contents[index])
		{
			if (curBlock->LRU > max)
			{
				max = curBlock->LRU;
				maxIndex = i;
			}
			i++;
		}
		return maxIndex;
	}

	private: void replaceLRU(int index, block* replacementBlock)
	{
		int assocIndex;
		if (compulsoryMiss(index,&assocIndex))
		{
			replacementBlock->victim = "none\n";
			updateLRU(index);
			copyContents(contents[index][assocIndex],replacementBlock);
		}
		else
		{
			assocIndex = getLRUIndex(index);
			std::string victim = "Something but unknown";
			
			std::string memory = contents[index][assocIndex]->fullMemory;
			std::string tag = contents[index][assocIndex]->tag;
			std::string dirty = "";
			if(contents[index][assocIndex]->dirty)
				dirty = "dirty";
			else
				dirty = "clean";
			victim = memory + " (tag " + tag + ", index " + std::to_string(index) + ", " + dirty + ")\n";
			replacementBlock->victim = victim;
			updateLRU(index);
			copyContents(contents[index][assocIndex],replacementBlock);
		}

	}

	private: void replaceOPT(int index, block* replacementBlock, int OPTStuff)
	{
		int assocIndex;
		if (compulsoryMiss(index,&assocIndex))
		{
			replacementBlock->victim = "none\n";
			copyContentsOPT(contents[index][assocIndex],replacementBlock,OPTStuff);
		}
		else
		{
			getMaxPriority(contents[index],&assocIndex);
			std::string victim = "Something but unknown";
			
			std::string memory = contents[index][assocIndex]->fullMemory;
			std::string tag = contents[index][assocIndex]->tag;
			std::string dirty = "";
			if(contents[index][assocIndex]->dirty)
				dirty = "dirty";
			else
				dirty = "clean";
			victim = memory + " (tag " + tag + ", index " + std::to_string(index) + ", " + dirty + ")\n";
			replacementBlock->victim = victim;
			copyContentsOPT(contents[index][assocIndex],replacementBlock,OPTStuff);
		}
	}



	//Check to see if memory is in cache or not
	//Returns false if miss, true if hit
	public: bool updateCache(std::string memoryAddress, block* curBlock, bool write, int OPTStuff){
		std::vector<block*> inCache = contents[curBlock->index];
		auto test = inCache[0];
		int assocIndex;
		bool hit = searchBlock(*curBlock,inCache,&assocIndex);
		
		if (hit)
		{
			if(write)
			{
				inCache[assocIndex]->dirty = true;
			}
			updateLRU(curBlock->index);
			if (replacement == REPLACEOPT)
				inCache[assocIndex]->priority = OPTStuff;
			inCache[assocIndex]->LRU = 0;
			return true;
		}

		
        if (replacement == REPLACEFIFO)
            replaceFIFO(curBlock->index,curBlock);
        else if (replacement == REPLACELRU)
            replaceLRU(curBlock->index,curBlock);
		else
			replaceOPT(curBlock->index,curBlock,OPTStuff);
		
		return false;
	}

	public: void setInvalid(std::string hexValue)
	{
		block temp;
		int indexOfHit = -1;
		decodeCache(hexValue,&temp);
		searchBlock(temp,contents[temp.index],&indexOfHit);
		if (indexOfHit > -1)
		{
			contents[temp.index][indexOfHit]->valid = false;
			outputFile << "L" << level << " invalidated: " << hexValue << " (tag " << temp.tag << ", index " << temp.index << ", ";
			if (contents[temp.index][indexOfHit]->dirty == true)
			{
				outputFile << "dirty)\n";
				outputFile << "L" << level << " writeback to main memory directly\n";
			}
			else
			{
				outputFile << "clean)\n";
			}
			
		}
		
		return;
	}

};

std::string readInput(std::string inputVal, bool* write)
{
	std::string hexValue = inputVal.substr(2);

	if (inputVal[0] == 'w')
		*write = true;
	else
		*write = false;

	return hexValue;
}

void invalidatePrevious(std::string victim, Cache* current)
{
	if (victim.compare("") == 0 || victim.compare("none\n") == 0) return;
	std::string hex = victim.substr(0,8);
	current->setInvalid(hex);


}

void queryCache1Layer(std::string input, unsigned int numberedRun, std::vector<Cache*> allCache, int OPTStuff,int maxRuns)
{

	bool write = false;
	std::string hex = readInput(input,&write);
	outputFile << "# " << numberedRun << " : ";
	if (write)
		outputFile << "write ";
	else
		outputFile << "read ";
	outputFile << hex << "\n";

	block currentBlock;
	Cache* current = allCache[0];

	current->decodeCache(hex,&currentBlock);
	hex = hex.substr(0,hex.length()-1);
	hex += "0";
	currentBlock.fullMemory = hex;
	
	if (write)
	{
		outputFile << "L" << current->getlevel() << " write : " << hex << " (tag " << currentBlock.tag << ", index " << currentBlock.index << ")\n";
		currentBlock.dirty = true;
	}
	else
	{
		outputFile << "L" << current->getlevel() << " read : " << hex << " (tag " << currentBlock.tag << ", index " << currentBlock.index << ")\n";
		currentBlock.dirty = false;
	}

	bool hit = current->updateCache(hex,&currentBlock,write,OPTStuff);

	if (write)
		L1WRITES++;
	else
		L1READS++;

	if (hit)
	{
		outputFile << "L" << current->getlevel() << " hit\n";

	}
	else
	{
		TOTALMEMORYTRAFFIC++;
		outputFile << "L" << current->getlevel() << " miss\n";
		outputFile << "L" << current->getlevel() << " victim: " << currentBlock.victim;

		if (currentBlock.victim.compare("none\n") != 0 && currentBlock.victim.compare("") != 0 && currentBlock.victim.substr(currentBlock.victim.size()-7,5).compare("dirty") == 0)
			{
				L1WRITEBACKS++;
				TOTALMEMORYTRAFFIC++;
			}

		if (write)
			L1WRITEMISS++;
		else
			L1MISSES++;
	}


	outputFile << "L" << current->getlevel() << " update " << replacePolicyName <<"" << "\n";
	if (write)
		outputFile <<"L" << current->getlevel() << " set dirty\n";


	if (numberedRun != maxRuns)
		outputFile << "----------------------------------------\n";
}

void queryCache2Layer(std::string input, unsigned int numberedRun, std::vector<Cache*> allCache, int OPTStuff,int maxRuns)
{

	bool write = false;
	std::string hex = readInput(input,&write);
	outputFile << "# " << numberedRun << " : ";
	if (write)
		outputFile << "write ";
	else
		outputFile << "read ";
	outputFile << hex << "\n";

	block currentBlock;
	Cache* current = allCache[0];
	Cache* nextLevel = allCache[1];

	current->decodeCache(hex,&currentBlock);
	hex = hex.substr(0,hex.length()-1);
	hex += "0";
	currentBlock.fullMemory = hex;
	
	if (write)
	{
		outputFile << "L" << current->getlevel() << " write : " << hex << " (tag " << currentBlock.tag << ", index " << currentBlock.index << ")\n";
		currentBlock.dirty = true;
	}
	else
	{
		outputFile << "L" << current->getlevel() << " read : " << hex << " (tag " << currentBlock.tag << ", index " << currentBlock.index << ")\n";
		currentBlock.dirty = false;
	}

	bool hit = current->updateCache(hex,&currentBlock,write,OPTStuff);

	if (write)
		L1WRITES++;
	else
		L1READS++;

	if (hit)
	{
		outputFile << "L" << current->getlevel() << " hit\n";

	}
	else
	{
		outputFile << "L" << current->getlevel() << " miss\n";
		outputFile << "L" << current->getlevel() << " victim: " << currentBlock.victim;

		if (write)
			L1WRITEMISS++;
		else
			L1MISSES++;
	}



	//NEW

	if(currentBlock.victim.compare("none\n") != 0 && currentBlock.victim.compare("") != 0)
	{
		

		if (currentBlock.victim.substr(currentBlock.victim.size()-7,5).compare("dirty") == 0)
		{
			L1WRITEBACKS++;
			L2WRITES++;

			block victimBlock;
			victimBlock.dirty = true;
			std::string newhex = currentBlock.victim.substr(0,8);
			nextLevel->decodeCache(newhex,&victimBlock);
			newhex = newhex.substr(0,newhex.length()-1);
			newhex += "0";
			victimBlock.fullMemory = newhex;

			outputFile << "L" << nextLevel->getlevel() << " write : " << newhex << " (tag " << victimBlock.tag << ", index " << victimBlock.index << ")\n";
			bool hit = nextLevel->updateCache(newhex,&victimBlock,true,OPTStuff);
			if (hit)
			{
				outputFile << "L" << nextLevel->getlevel() << " hit\n";
			}
			else
			{
				L2WRITEMISS++;

				outputFile << "L" << nextLevel->getlevel() << " miss\n";
				outputFile << "L" << nextLevel->getlevel() << " victim: " << victimBlock.victim;

			}
			outputFile << "L" << nextLevel->getlevel() << " update " << replacePolicyName <<"\n";
			outputFile << "L" << nextLevel->getlevel() << " set dirty\n";

		}
	}

	//OLD
	if (!hit)
	{


		nextLevel->decodeCache(hex,&currentBlock);
		hex = hex.substr(0,hex.length()-1);
		hex += "0";
		currentBlock.fullMemory = hex;

		if (write)
		{
			outputFile << "L" << nextLevel->getlevel() << " read : " << hex << " (tag " << currentBlock.tag << ", index " << currentBlock.index << ")\n";
			currentBlock.dirty = false;
		}
		else
		{
			outputFile << "L" << nextLevel->getlevel() << " read : " << hex << " (tag " << currentBlock.tag << ", index " << currentBlock.index << ")\n";
			currentBlock.dirty = false;
		}

		bool hit = nextLevel->updateCache(hex,&currentBlock,false,OPTStuff);

		L2READS++;


		if (hit)
		{
			outputFile << "L" << nextLevel->getlevel() << " hit\n";

		}
		else
		{
			L2MISSES++;

			outputFile << "L" << nextLevel->getlevel() << " miss\n";
			outputFile << "L" << nextLevel->getlevel() << " victim: " << currentBlock.victim;


			if (currentBlock.victim.compare("none\n") != 0 && currentBlock.victim.compare("") != 0 && currentBlock.victim.substr(currentBlock.victim.size()-7,5).compare("dirty") == 0)
			{
				L2WRITEBACKS++;
				TOTALMEMORYTRAFFIC++;
			}

			if (Inclusive)
			{
				invalidatePrevious(currentBlock.victim,current);
			}
			TOTALMEMORYTRAFFIC++;
		}
		outputFile << "L" << nextLevel->getlevel() << " update " << replacePolicyName <<"" << "\n";
	}


	outputFile << "L" << current->getlevel() << " update " << replacePolicyName <<"" << "\n";
	if (write)
		outputFile <<"L" << current->getlevel() << " set dirty\n";


	if (numberedRun != maxRuns)
		outputFile << "----------------------------------------\n";

}



void preProcessInputs(std::vector<std::string> allQueries,std::vector<int>& timeSince, Cache& cache)
{
	std::map<std::string,unsigned int> temp;

	for (int extra = allQueries.size()-1; extra >= 0; extra--)
	{
		auto line = allQueries[extra];
		bool dontNeed;
		std::string instruction = readInput(line,&dontNeed);
		std::string hex = cache.getMemWithoutOffset(instruction);

		auto ret = temp.insert(std::pair<std::string,unsigned int>(hex,extra));
		if(ret.second == false)
		{
			int beforeInsert = temp[hex];
			timeSince[extra] = beforeInsert;
			temp[hex] = extra;
		}
	}
}

void printStats()
{
		std::cout << "===== Simulation results (raw) =====\n";
		std::cout << "a. number of L1 reads:			"<<L1READS<<"\n";
		std::cout << "b. number of L1 read misses:	"<<L1MISSES<<"\n";
		std::cout << "c. number of L1 writes:			"<<L1WRITES<<"\n";
		std::cout << "d. number of L1 write misses:	"<<L1WRITEMISS<<"\n";
		std::cout << "e. L1 miss rate:				"<<L1MISSRATE<<"\n";
		std::cout << "f. number of L1 writebacks:		"<<L1WRITEBACKS<<"\n";
		std::cout << "g. number of L2 reads:			"<<L2READS<<"\n";
		std::cout << "h. number of L2 read misses:	"<<L2MISSES<<"\n";
		std::cout << "i. number of L2 writes:			"<<L2WRITES<<"\n";
		std::cout << "j. number of L2 write misses:	"<<L2WRITEMISS<<"\n";
		if (L2MISSRATE == 0)
			std::cout << "k. L2 miss rate:				0"<<"\n";
		else 
			std::cout << "k. L2 miss rate:				"<<L2MISSRATE<<"\n";
		std::cout << "l. number of L2 writebacks:		"<<L2WRITEBACKS<<"\n";
		std::cout << "m. total memory traffic:		"<<TOTALMEMORYTRAFFIC<<"\n";

}

int main(int argc, char *argv[]) {

		std::string blockSize = argv[1];
		std::string L1Size = argv[2];
		std::string L1Assoc = argv[3];
		std::string L2Size = argv[4];
		std::string L2Assoc = argv[5];
		std::string replacePolicy = argv[6];
		std::string inclusionProperty = argv[7];
		std::string traceFile = argv[8];


		int bSize = stoi(blockSize);
		int l1size = stoi(L1Size);
		int l2size = stoi(L2Size);
		int l1assoc = stoi(L1Assoc);
		int l2assoc = stoi(L2Assoc);
		int replace = stoi(replacePolicy);
		Inclusive = stoi(inclusionProperty);


		if (Inclusive == 0)
			inclsuivePolicyName = "non-inclusive";
		else 
			inclsuivePolicyName = "inclusive";

		if (replace == 0)
			replacePolicyName = "LRU";
		else if (replace == 1)
			replacePolicyName = "FIFO";
		else
			replacePolicyName = "optimal";

	std::cout << "===== Simulator configuration =====\n";
	std::cout << "BLOCKSIZE:             " + blockSize + "\n";
	std::cout << "L1_SIZE:               " + L1Size + "\n";
	std::cout << "L1_ASSOC:              " + L1Assoc + "\n";
	std::cout << "L2_SIZE:               " + L2Size + "\n";
	std::cout << "L2_ASSOC:              " + L2Assoc + "\n";
	std::cout << "REPLACEMENT POLICY:    " + replacePolicyName + "\n";
	std::cout << "INCLUSION PROPERTY:    " + inclsuivePolicyName + "\n";
	std::cout << "trace_file:            " + traceFile + "\n";

	std::vector<Cache*> allLines;
	
	std::vector<std::string> allInputLines;

	std::string filename = traceFile;

	std::ifstream inputFile(filename);
	std::string line;
	std::vector<int> OPTStuff;
    // Read the file line by line
    while (std::getline(inputFile, line)) {
        allInputLines.push_back(line);
		OPTStuff.push_back(1000000);
    }


	Cache temp(1,l1size,l1assoc,bSize,replace);

	if (replace == REPLACEOPT)
		preProcessInputs(allInputLines,OPTStuff,temp);

	Cache L1(1,l1size,l1assoc,bSize,replace);

	Cache* L2 = NULL;
	if (l2size != 0)
		L2 = new Cache(2,l2size,l2assoc,bSize,replace);

	allLines.push_back(&L1);
	if (l2size != 0)
		allLines.push_back(L2);

    inputFile.close(); // Close the file
	int i = 1;
	
	for (auto line: allInputLines)
	{
		if(l2size == 0)
			queryCache1Layer(line,i,allLines,OPTStuff[i-1],100000);
		else
			queryCache2Layer(line,i,allLines,OPTStuff[i-1],100000);
		i++;
	}
	L1MISSRATE = (double)(L1MISSES + L1WRITEMISS)/ (double)(L1READS + L1WRITES);
	if (l2size != 0)
		L2MISSRATE = (double)(L2MISSES)/ (double)(L2READS );
	outputFile << std::fixed;
	outputFile << std::setprecision(6);
	std::cout << std::fixed;
	std::cout << std::setprecision(6);

	L1.printCacheFile();
	if (l2size != 0)
		L2->printCacheFile();
	printStats();
	
	delete(L2);

	return 0;
	
}



