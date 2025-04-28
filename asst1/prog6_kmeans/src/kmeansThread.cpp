#include <algorithm>
#include <iostream>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <thread>
#include <string>

#include "CycleTimer.h"

using namespace std;

typedef struct
{
	// Control work assignments
	int start, end;

	// Shared by all functions
	double *data;	// * (M x N)
	double *clusterCentroids;	// * (K x N)
	int *clusterAssignments;	// * (M)
	double *currCost;    // * 
	int threadIndex;
	int mThread;
	int mStart;
	int M, N, K;
} WorkerArgs;

/**
 * Checks if the algorithm has converged.
 *
 * @param prevCost Pointer to the K dimensional array containing cluster costs
 *    from the previous iteration.
 * @param currCost Pointer to the K dimensional array containing cluster costs
 *    from the current iteration.
 * @param epsilon Predefined hyperparameter which is used to determine when
 *    the algorithm has converged.
 * @param K The number of clusters.
 *
 * NOTE: DO NOT MODIFY THIS FUNCTION!!!
 */
static bool stoppingConditionMet(double *prevCost, double *currCost,
								 double epsilon, int K)
{
	for (int k = 0; k < K; k++)
	{
		if (abs(prevCost[k] - currCost[k]) > epsilon)
			return false;
	}
	return true;
}

/**
 * Computes L2 distance between two points of dimension nDim.
 *
 * @param x Pointer to the beginning of the array representing the first
 *     data point.
 * @param y Poitner to the beginning of the array representing the second
 *     data point.
 * @param nDim The dimensionality (number of elements) in each data point
 *     (must be the same for x and y).
 */
double dist(double *x, double *y, int nDim)
{
	double accum = 0.0;
	for (int i = 0; i < nDim; i++)
	{
		accum += pow((x[i] - y[i]), 2);
	}
	return sqrt(accum);
}

void computeAssignments(WorkerArgs *const args)
{
	double *minDist = new double[args->M];

	// Initialize arrays
	for (int m = 0; m < args->M; m++)
	{
		minDist[m] = 1e30;
		args->clusterAssignments[m] = -1;
	}

	// Assign datapoints to closest centroids
	for (int k = args->start; k < args->end; k++)
	{
		for (int m = 0; m < args->M; m++)
		{
			double d = dist(&args->data[m * args->N],
							&args->clusterCentroids[k * args->N], args->N);
			if (d < minDist[m])
			{
				minDist[m] = d;
				args->clusterAssignments[m] = k;
			}
		}
	}

	free(minDist);
}

/**
 * Given the cluster assignments, computes the new centroid locations for
 * each cluster.
 */
void computeCentroids(WorkerArgs *const args)
{
	int *counts = new int[args->K];

	// Zero things out
	for (int k = 0; k < args->K; k++)
	{
		counts[k] = 0;
		for (int n = 0; n < args->N; n++)
		{
			args->clusterCentroids[k * args->N + n] = 0.0;
		}
	}

	// Sum up contributions from assigned examples
	for (int m = 0; m < args->M; m++)
	{
		int k = args->clusterAssignments[m];
		for (int n = 0; n < args->N; n++)
		{
			args->clusterCentroids[k * args->N + n] +=
				args->data[m * args->N + n];
		}
		counts[k]++;
	}

	// Compute means
	for (int k = 0; k < args->K; k++)
	{
		counts[k] = max(counts[k], 1); // prevent divide by 0
		for (int n = 0; n < args->N; n++)
		{
			args->clusterCentroids[k * args->N + n] /= counts[k];
		}
	}

	free(counts);
}

/**
 * Computes the per-cluster cost. Used to check if the algorithm has converged.
 */
void computeCost(WorkerArgs *const args)
{
	double *accum = new double[args->K];

	// Zero things out
	for (int k = 0; k < args->K; k++)
	{
		accum[k] = 0.0;
	}

	// Sum cost for all data points assigned to centroid
	for (int m = 0; m < args->M; m++)
	{
		int k = args->clusterAssignments[m];
		accum[k] += dist(&args->data[m * args->N],
						 &args->clusterCentroids[k * args->N], args->N);
	}

	// Update costs
	for (int k = args->start; k < args->end; k++)
	{
		args->currCost[k] = accum[k];
	}

	free(accum);
}



void computeAssignmentsThread(WorkerArgs *const args)
{
	double *minDist = new double[args->mThread];	// * minDist for points.

	// Initialize arrays
	for (int m = 0; m < args->mThread; m++)
	{
		minDist[m] = 1e30;
		args->clusterAssignments[args->mStart + m] = -1;
	}

	// Assign datapoints to closest centroids
	for (int k = args->start; k < args->end; k++)
	{
		for (int m = 0; m < args->mThread; m++)
		{
			double d = dist(&args->data[(args->mStart + m) * args->N],
							&args->clusterCentroids[k * args->N], args->N);
			if (d < minDist[m])
			{
				minDist[m] = d;
				args->clusterAssignments[args->mStart + m] = k;
			}
		}
	}

	free(minDist);
}

void computeAssignmentsThreads(WorkerArgs *const workArgsList, const int &numThread)
{
	std::thread workers[numThread];
	for (int i = 1; i < numThread; ++i)
	{
		workers[i] = std::thread(computeAssignmentsThread, &workArgsList[i]);
	}
	computeAssignmentsThread(&workArgsList[0]);

	for (int i = 1; i < numThread; ++i)
	{
		workers[i].join();
	}
}


void computeCentroidsThread(WorkerArgs *const args, int *counts, double *clusterCentroids, const int &numThread)
{
	// Sum up contributions from assigned examples
	for (int m = 0; m < args->mThread; m++)
	{
		int k = args->clusterAssignments[args->mStart + m];	// * get the cluster which point m belong to.
		counts[args->threadIndex * args->K + k]++;
		for (int n = 0; n < args->N; n++)
		{
			clusterCentroids[k * (numThread * args->N) + args->threadIndex * args->N + n] += args->data[(args->mStart + m) * args->N + n];
		}
	}

}

void computeCentroidsThreads(WorkerArgs *const workArgsList, const int &numThread)
{
	WorkerArgs *args = &workArgsList[0];
	int *countsThreads = new int[args->K * numThread];	   // * (K) how many points assigned to each cluster.
	double *clusterCentroidsThreads = new double[args->K * numThread * args->N];	   // * (K x numThread x N) how many points assigned to each cluster.
	// give countsThreads and clear clusterCentroids

	for (int k = 0; k < args->K; k++)
	{
		// countsThreads[k] = 0;
		for (int i = 0; i < numThread; i++){
			countsThreads[i * args->K + k] = 0;
			for (int n = 0; n < args->N; n++)
			{
				clusterCentroidsThreads[k * (numThread * args->N) + i * args->N + n] = 0.0;
			}
		}
		for (int n = 0; n < args->N; n++){
			args->clusterCentroids[k * args->N + n] = 0;
		}
	}

	std::thread workers[numThread];
	for (int i = 1; i < numThread; ++i)
	{
		workers[i] = std::thread(computeCentroidsThread, &workArgsList[i], countsThreads, clusterCentroidsThreads, numThread);
	}
	computeCentroidsThread(&workArgsList[0], countsThreads, clusterCentroidsThreads, numThread);

	for (int i = 1; i < numThread; ++i)
	{
		workers[i].join();
	}

	// Compute means
	int counts[args->K];
	
	for (int k = 0; k < args->K; k++)
	{
		counts[k] = 0;
		for (int i = 0; i < numThread; ++i)
		{
			counts[k] += countsThreads[i * args->K + k];
			for (int n = 0; n < args->N; ++n)
			{
				args->clusterCentroids[k * args->N + n] += clusterCentroidsThreads[k * (numThread * args->N) + i * args->N + n];
			}
		}
	}
	free(countsThreads);
	free(clusterCentroidsThreads);

	for (int k = 0; k < args->K; k++)
	{
		counts[k] = max(counts[k], 1); // prevent divide by 0
		for (int n = 0; n < args->N; n++)
		{
			args->clusterCentroids[k * args->N + n] /= counts[k];
		}
	}

}


void computeCostThread(WorkerArgs *const args, double *accum)
{
	// Sum cost for all data points assigned to centroid
	for (int m = 0; m < args->mThread; m++)
	{
		int k = args->clusterAssignments[args->mStart + m];
		accum[args->threadIndex * args->K + k] += 
			dist(&args->data[(args->mStart + m) * args->N], &args->clusterCentroids[k * args->N], args->N);
	}
}

void computeCostThreads(WorkerArgs *const workArgsList, const int &numThread)
{
	WorkerArgs *args = &workArgsList[0];
	double *accumThreads = new double[args->K * numThread];

	// Zero things out
	for (int k = 0; k < args->K; k++)
	{
		accumThreads[k] = 0.0;
		for (int i = 0; i < numThread; i++){
			accumThreads[i * args->K + k] = 0;
		}
	}

	std::thread workers[numThread];
	for (int i = 1; i < numThread; ++i)
	{
		workers[i] = std::thread(computeCostThread, &workArgsList[i], accumThreads);
	}
	computeCostThread(&workArgsList[0], accumThreads);

	for (int i = 1; i < numThread; ++i)
	{
		workers[i].join();
	}

	double accum[args->K];
	
	for (int k = 0; k < args->K; k++)
	{
		accum[k] = 0;
		for (int i = 0; i < numThread; ++i)
		{
			accum[k] += accumThreads[i * args->K + k];
		}
	}
	free(accumThreads);

	// Update costs
	for (int k = args->start; k < args->end; k++)
	{
		args->currCost[k] = accum[k];
	}
}


void workerThreadStart(WorkerArgs *const args, const int &numThread)
{
	computeAssignmentsThreads(args, numThread);
	computeCentroidsThreads(args, numThread);
	computeCostThreads(args, numThread);
}


/**
 * Computes the K-Means algorithm, using std::thread to parallelize the work.
 *
 * @param data Pointer to an array of length M*N representing the M different N
 *     dimensional data points clustered. The data is layed out in a "data point
 *     major" format, so that data[i*N] is the start of the i'th data point in
 *     the array. The N values of the i'th datapoint are the N values in the
 *     range data[i*N] to data[(i+1) * N].
 * @param clusterCentroids Pointer to an array of length K*N representing the K
 *     different N dimensional cluster centroids. The data is laid out in
 *     the same way as explained above for data.
 * @param clusterAssignments Pointer to an array of length M representing the
 *     cluster assignments of each data point, where clusterAssignments[i] = j
 *     indicates that data point i is closest to cluster centroid j.
 * @param M The number of data points to cluster.
 * @param N The dimensionality of the data points.
 * @param K The number of cluster centroids.
 * @param epsilon The algorithm is said to have converged when
 *     |currCost[i] - prevCost[i]| < epsilon for all i where i = 0, 1, ..., K-1
 */
void kMeansThread(double *data, double *clusterCentroids, int *clusterAssignments,
				  int M, int N, int K, double epsilon)
{

	// Used to track convergence, cost is the sum of dist between point and corresponding center for a cluster.
	double *prevCost = new double[K];
	double *currCost = new double[K];

	// The WorkerArgs array is used to pass inputs to and return output from
	// functions.
	WorkerArgs args;
	args.data = data;
	args.clusterCentroids = clusterCentroids;
	args.clusterAssignments = clusterAssignments;
	args.currCost = currCost;
	args.M = M;
	args.N = N;
	args.K = K;
	args.start = 0;
	args.end = K;

	int numThread = 4;
	int mThread = M / numThread;
	WorkerArgs workArgsList[numThread];

	for (int i = 0; i < numThread; ++i)
	{
		workArgsList[i].data = data;
		workArgsList[i].clusterCentroids = clusterCentroids;
		workArgsList[i].clusterAssignments = clusterAssignments;
		workArgsList[i].currCost = currCost;
		workArgsList[i].M = M;
		workArgsList[i].N = N;
		workArgsList[i].K = K;
		workArgsList[i].start = 0;
		workArgsList[i].end = K;
		workArgsList[i].threadIndex = i;
		workArgsList[i].mThread = mThread;
		workArgsList[i].mStart = i * mThread;
	}

	// Initialize arrays to track cost
	for (int k = 0; k < K; k++)
	{
		prevCost[k] = 1e30;
		currCost[k] = 0.0;
	}

	/* Main K-Means Algorithm Loop */
	int iter = 0;
	while (!stoppingConditionMet(prevCost, currCost, epsilon, K))	// * if cost of every cluster converge
	{
		// Update cost arrays (for checking convergence criteria)
		for (int k = 0; k < K; k++)
		{
			prevCost[k] = currCost[k];
		}

		// Setup args struct

		double t1_ = CycleTimer::currentSeconds();
		computeAssignments(&args);
		computeCentroids(&args);
		computeCost(&args);
		double t2_ = CycleTimer::currentSeconds();
		printf("iter %d, cost %.3f %.3f %.3f total time %.3f\n", iter, currCost[0], currCost[1], currCost[2], t2_-t1_);
		
		// double t1 = CycleTimer::currentSeconds();
		// workerThreadStart(workArgsList, numThread);
		// double t2 = CycleTimer::currentSeconds();
		// printf("iter %d, cost %.3f %.3f %.3f total time %.3f\n", iter, currCost[0], currCost[1], currCost[2], t2-t1);

		iter++;
	}

	free(currCost);
	free(prevCost);
}
